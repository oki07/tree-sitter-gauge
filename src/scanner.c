/*
 * Line classification for Gauge specification and concept files.
 *
 * Gauge reads a file line by line, and what a line is depends on a little
 * state left by the lines before it (Gauge's parser/lex.go):
 *
 * - a blank line right after a step is skipped; elsewhere it is a comment;
 * - a line of `=` or `-` under a comment (or under a line that keeps the
 *   comment state, such as a table row) turns that line into a
 *   specification or scenario heading;
 * - a table row is the header of a new table unless a table is open;
 * - a tags line ending in a comma makes the next line a tags line too;
 * - a line holding only `"""` after a step opens a multi-line parameter
 *   that runs to the next such line.
 *
 * Gauge keeps the first tags of the specification and of each scenario and
 * ignores the others (parser/convert.go), which a tags line can be told
 * from only by what came before it in the file. The scanner gives such a
 * line its own token, IGNORED_TAGS_START, and a tags line right under
 * another, which Gauge adds to it, TAGS_CONTINUATION.
 *
 * This scanner keeps that state and gives every line a token that names its
 * class. The token covers the line's indentation and its marker (`*`, `#`,
 * `##`); the rest of the line is read by the grammar, and the line ends with
 * a NEWLINE token. A heading made by an underline gets its UNDERLINE token
 * after its text line; a multi-line parameter is one DOCSTRING token.
 *
 * Only `\n` ends a line. Indentation and trailing space are what Go's
 * strings.TrimSpace removes. No C library function is called: grammars run
 * in Zed as WebAssembly with a small runtime.
 */

#include "tree_sitter/alloc.h"
#include "tree_sitter/parser.h"

#include <stdbool.h>
#include <stdint.h>

enum TokenType {
  BLANK_START,
  STEP_BLANK_START,
  COMMENT_START,
  SPEC_HEADING_START,
  SCENARIO_HEADING_START,
  SPEC_UNDERLINED_START,
  SCENARIO_UNDERLINED_START,
  UNDERLINE,
  STEP_MARKER,
  DOCSTRING,
  TAGS_START,
  IGNORED_TAGS_START,
  TAGS_CONTINUATION,
  TABLE_HEADER_START,
  TABLE_ROW_START,
  EXTERNAL_TABLE_START,
  TEARDOWN_START,
  NEWLINE,
};

typedef struct {
  /* Gauge's lexer states (lex.go): commentScope, tableScope, tagsScope. */
  bool comment_scope;
  bool table_scope;
  bool tags_scope;
  /* The last token Gauge made is a step: a blank line now is skipped. */
  bool after_step;
  /* Inside a line, between its class token and its NEWLINE. */
  bool mid_line;
  /* The next line opens the multi-line parameter of the step before it. */
  bool docstring_next;
  /* Lines the next UNDERLINE token covers. */
  uint16_t underline_lines;
  /* Where Gauge puts a tags line: the specification heading is seen, a
   * scenario is open, and which of the two has its tags. */
  bool in_specification;
  bool in_scenario;
  bool specification_tags;
  bool scenario_tags;
  /* The line before is a tags line. */
  bool after_tags;
} Scanner;

static bool is_space(int32_t c) {
  /* unicode.IsSpace, which strings.TrimSpace uses. */
  switch (c) {
    case '\t': case '\n': case '\v': case '\f': case '\r': case ' ':
    case 0x85: case 0xA0: case 0x1680: case 0x2028: case 0x2029:
    case 0x202F: case 0x205F: case 0x3000:
      return true;
    default:
      return c >= 0x2000 && c <= 0x200A;
  }
}

static int32_t lower(int32_t c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static bool at_line_end(TSLexer *lexer) {
  return lexer->eof(lexer) || lexer->lookahead == '\n';
}

static void skip_line(TSLexer *lexer) {
  while (!at_line_end(lexer)) lexer->advance(lexer, false);
  if (!lexer->eof(lexer)) lexer->advance(lexer, false);
}

/* What Gauge needs to know about one line, read up to its '\n'. */
typedef struct {
  uint32_t length;   /* runes in the trimmed line */
  int32_t first[6];  /* its first runes, 0 past its end */
  int32_t last;      /* its last rune */
  bool all_equals, all_dashes, all_underscores, all_quotes;
  bool table_keyword; /* ^table\s*: as in isDataTable */
  bool step_fails;    /* processStep would return an error */
} Line;

enum { IN_DEFAULT = 1, IN_QUOTES = 2, IN_ESCAPE = 4, IN_DYNAMIC = 8, IN_SPECIAL = 16 };

/*
 * Reads the line from the current position to its '\n' (not consumed).
 * When `mark` is set, the token end is placed after the indentation and,
 * for a line starting with `*`, `#` or `##`, after that marker.
 */
static void read_line(TSLexer *lexer, Line *line, bool mark) {
  *line = (Line){0};
  while (!at_line_end(lexer) && is_space(lexer->lookahead)) lexer->advance(lexer, false);
  if (mark) lexer->mark_end(lexer);

  bool equals_broken = false, dashes_broken = false, underscores_broken = false,
       quotes_broken = false, space_pending = false;
  uint32_t seen = 0;
  /* isDataTable: `table`, then ASCII spaces, then `:`. 0-4 letters, 5 spaces, 6 done, -1 failed. */
  int keyword_state = 0;
  static const char keyword[] = "table";
  /* processStepText over the step value, as of its last non-space rune. */
  int step_state = IN_DEFAULT, step_last = -1, step_state_at_last = IN_DEFAULT;
  bool step_reserved = false;

  while (!at_line_end(lexer)) {
    int32_t c = lexer->lookahead;
    lexer->advance(lexer, false);
    if (mark && seen == 0 && (c == '*' || c == '#')) lexer->mark_end(lexer);
    if (mark && seen == 1 && line->first[0] == '#' && c == '#') lexer->mark_end(lexer);
    if (seen < 6) line->first[seen] = c;
    seen++;

    bool space = is_space(c);
    if (!space) {
      if (space_pending) equals_broken = dashes_broken = underscores_broken = quotes_broken = true;
      space_pending = false;
      if (c != '=') equals_broken = true;
      if (c != '-') dashes_broken = true;
      if (c != '_') underscores_broken = true;
      if (c != '"') quotes_broken = true;
      line->last = c;
      line->length = seen;
    } else {
      space_pending = true;
    }

    if (keyword_state >= 0 && keyword_state < 5) {
      keyword_state = lower(c) == keyword[keyword_state] ? keyword_state + 1 : -1;
    } else if (keyword_state == 5) {
      if (c == ':') keyword_state = 6;
      else if (!(c == ' ' || c == '\t' || c == '\f' || c == '\r')) keyword_state = -1;
    }

    if (seen > 1 && line->first[0] == '*') {
      if (step_state == IN_ESCAPE) {
        step_state = step_last;
      } else if (c == '\\') {
        step_last = step_state;
        step_state = IN_ESCAPE;
      } else if (c == '<' && step_state == IN_DEFAULT) {
        step_state = IN_DYNAMIC;
      } else if (c == '>' && (step_state & IN_DYNAMIC)) {
        step_state = IN_DEFAULT;
      } else if (c == ':' && step_state == IN_DYNAMIC) {
        step_state |= IN_SPECIAL;
      } else if (c == '"' && step_state == IN_DEFAULT) {
        step_state = IN_QUOTES;
      } else if (c == '"' && (step_state & IN_QUOTES)) {
        step_state = IN_DEFAULT;
      } else if ((c == '{' || c == '}') && step_state == IN_DEFAULT) {
        step_reserved = true;
      }
      if (!space) step_state_at_last = step_state;
    }
  }

  for (uint32_t i = line->length; i < 6; i++) line->first[i] = 0;
  bool any = line->length > 0;
  line->all_equals = any && !equals_broken;
  line->all_dashes = any && !dashes_broken;
  line->all_underscores = any && !underscores_broken;
  line->all_quotes = any && !quotes_broken;
  line->table_keyword = keyword_state == 6;
  line->step_fails = line->length == 1 || step_reserved ||
                     step_state_at_last == IN_QUOTES || (step_state_at_last & IN_DYNAMIC);
}

static bool is_docstring_fence(const Line *line) {
  return line->length == 3 && line->all_quotes;
}

static bool starts_with_tags(const Line *line) {
  const int32_t *f = line->first;
  if (lower(f[0]) != 't' || lower(f[1]) != 'a' || lower(f[2]) != 'g' || lower(f[3]) != 's') return false;
  return f[4] == ':' || (f[4] == ' ' && f[5] == ':');
}

static void clear(Scanner *s) {
  s->comment_scope = false;
  s->table_scope = false;
  s->tags_scope = false;
}

/* Consumes a multi-line parameter: the opening `"""` line to the closing one. */
static void skip_docstring(TSLexer *lexer) {
  Line line;
  skip_line(lexer);
  while (!lexer->eof(lexer)) {
    read_line(lexer, &line, false);
    skip_line(lexer);
    if (is_docstring_fence(&line)) return;
  }
}

/* Reads the next line; false at the end of the file. */
static bool next_line(TSLexer *lexer, Line *line) {
  skip_line(lexer);
  if (lexer->eof(lexer)) return false;
  read_line(lexer, line, false);
  return true;
}

/*
 * With the lexer on a `"""` line after a step: whether a closing one follows
 * (extractMultilineContent). Without it, nothing is taken from the lines.
 */
static bool docstring_closes(TSLexer *lexer) {
  Line line;
  while (next_line(lexer, &line)) {
    if (is_docstring_fence(&line)) return true;
  }
  return false;
}

/*
 * After a line whose token leaves Gauge's comment state set, with `line`
 * the next line already read: the lines of `=` or `-` that follow turn it
 * into a heading (isSpecUnderline, isScenarioUnderline). Returns the
 * heading's kind, or 0, and the number of lines the underline covers. Blank
 * lines between are skipped after a step, whose token Gauge keeps through
 * them.
 */
static int underline_follows(TSLexer *lexer, Line line, bool after_step, bool value_empty, uint16_t *lines) {
  int kind = 0;
  uint16_t count = 0, blanks = 0;
  for (;;) {
    /* The count is kept in the scanner's state; a longer run is cut. */
    if (count + blanks >= UINT16_MAX - 1) break;
    if (line.length == 0 && after_step && kind == 0) {
      blanks++;
    } else if (line.all_equals || line.all_dashes) {
      kind = line.all_equals ? SPEC_UNDERLINED_START : SCENARIO_UNDERLINED_START;
      count += blanks + 1;
      blanks = 0;
      /* A scenario heading with a name clears the state: no further underline joins it. */
      if (kind == SCENARIO_UNDERLINED_START && !value_empty) break;
    } else {
      break;
    }
    if (!next_line(lexer, &line)) break;
  }
  *lines = count;
  return kind;
}

static bool scan(Scanner *s, TSLexer *lexer, const bool *valid) {
  if (s->mid_line) {
    if (!valid[NEWLINE]) return false;
    if (!lexer->eof(lexer)) {
      if (lexer->lookahead != '\n') return false;
      lexer->advance(lexer, false);
    }
    lexer->mark_end(lexer);
    s->mid_line = false;
    lexer->result_symbol = NEWLINE;
    return true;
  }

  if (s->underline_lines > 0) {
    if (!valid[UNDERLINE]) return false;
    for (uint16_t i = 0; i < s->underline_lines; i++) skip_line(lexer);
    lexer->mark_end(lexer);
    s->underline_lines = 0;
    lexer->result_symbol = UNDERLINE;
    return true;
  }

  if (s->docstring_next) {
    if (!valid[DOCSTRING]) return false;
    skip_docstring(lexer);
    lexer->mark_end(lexer);
    s->docstring_next = false;
    lexer->result_symbol = DOCSTRING;
    return true;
  }

  if (lexer->eof(lexer)) return false;

  Line line;
  read_line(lexer, &line, true);
  const int32_t *f = line.first;
  int kind;
  bool value_empty = false;

  if (line.length == 0) {
    if (s->after_step) {
      if (!valid[STEP_BLANK_START]) return false;
      s->mid_line = true;
      lexer->result_symbol = STEP_BLANK_START;
      return true;
    }
    kind = BLANK_START;
    value_empty = true;
    clear(s);
    s->comment_scope = true;
  } else if (f[0] == '#' && f[1] == '#' && f[2] != '#') {
    kind = SCENARIO_HEADING_START;
    value_empty = line.length == 2;
    if (!value_empty) clear(s);
  } else if (f[0] == '#' && f[1] != '#') {
    kind = SPEC_HEADING_START;
    value_empty = line.length == 1;
  } else if (line.all_equals || line.all_dashes) {
    /* Not joined to the line above, so a comment. */
    kind = COMMENT_START;
    clear(s);
    s->comment_scope = true;
  } else if (f[0] == '*' && f[1] != '*') {
    kind = STEP_MARKER;
    value_empty = line.length == 1;
  } else if (starts_with_tags(&line) || s->tags_scope) {
    bool *seen = s->in_scenario ? &s->scenario_tags : &s->specification_tags;
    kind = s->after_tags ? TAGS_CONTINUATION : *seen ? IGNORED_TAGS_START : TAGS_START;
    *seen = true;
    clear(s);
    s->tags_scope = line.last == ',';
  } else if (f[0] == '|' && line.last == '|') {
    kind = s->table_scope ? TABLE_ROW_START : TABLE_HEADER_START;
    s->table_scope = true;
  } else if (line.table_keyword) {
    kind = EXTERNAL_TABLE_START;
  } else if (line.all_underscores) {
    kind = TEARDOWN_START;
  } else {
    kind = COMMENT_START;
    clear(s);
    s->comment_scope = true;
  }

  Line next;
  bool has_next = next_line(lexer, &next);

  s->after_step = false;
  if (kind == STEP_MARKER) {
    s->after_step = true;
    if (has_next && is_docstring_fence(&next) && docstring_closes(lexer)) {
      s->docstring_next = true;
      /* processStep checks no parameters in a step with a multi-line one. */
      if (!value_empty) clear(s);
    } else if (!line.step_fails) {
      clear(s);
    }
  }

  if (s->comment_scope && !s->docstring_next && has_next) {
    uint16_t lines;
    int heading = underline_follows(lexer, next, kind == STEP_MARKER, value_empty, &lines);
    if (heading) {
      kind = heading;
      s->underline_lines = lines;
      s->after_step = false;
      if (heading == SCENARIO_UNDERLINED_START && !value_empty) clear(s);
    }
  }

  s->after_tags = kind == TAGS_START || kind == IGNORED_TAGS_START || kind == TAGS_CONTINUATION;

  /* Gauge ignores a scenario before the specification heading; a teardown
   * ends the scenario. */
  if (kind == SPEC_HEADING_START || kind == SPEC_UNDERLINED_START) {
    s->in_specification = true;
  } else if ((kind == SCENARIO_HEADING_START || kind == SCENARIO_UNDERLINED_START) && s->in_specification) {
    s->in_scenario = true;
    s->scenario_tags = false;
  } else if (kind == TEARDOWN_START) {
    s->in_scenario = false;
  }

  if (!valid[kind]) return false;
  s->mid_line = true;
  lexer->result_symbol = kind;
  return true;
}

static void *create(void) { return ts_calloc(1, sizeof(Scanner)); }

static void destroy(void *payload) { ts_free(payload); }

static unsigned serialize(void *payload, char *buffer) {
  Scanner *s = payload;
  buffer[0] = (char)((s->comment_scope << 0) | (s->table_scope << 1) | (s->tags_scope << 2) |
                     (s->after_step << 3) | (s->mid_line << 4) | (s->docstring_next << 5));
  buffer[1] = (char)(s->underline_lines & 0xFF);
  buffer[2] = (char)(s->underline_lines >> 8);
  buffer[3] = (char)((s->in_specification << 0) | (s->in_scenario << 1) |
                     (s->specification_tags << 2) | (s->scenario_tags << 3) | (s->after_tags << 4));
  return 4;
}

static void deserialize(void *payload, const char *buffer, unsigned length) {
  Scanner *s = payload;
  *s = (Scanner){0};
  if (length < 4) return;
  uint8_t flags = (uint8_t)buffer[0];
  s->comment_scope = flags & 1;
  s->table_scope = flags & 2;
  s->tags_scope = flags & 4;
  s->after_step = flags & 8;
  s->mid_line = flags & 16;
  s->docstring_next = flags & 32;
  s->underline_lines = (uint16_t)((uint8_t)buffer[1] | ((uint8_t)buffer[2] << 8));
  uint8_t scope = (uint8_t)buffer[3];
  s->in_specification = scope & 1;
  s->in_scenario = scope & 2;
  s->specification_tags = scope & 4;
  s->scenario_tags = scope & 8;
  s->after_tags = scope & 16;
}

/*
 * The entry points of both grammars, which read lines alike (Gauge's
 * concept parser uses the specification lexer) and share the externals in
 * the same order. concept/src/scanner.c is a link to this file, so that
 * each grammar's own src/scanner.c is this file and changes with it: Zed
 * rebuilds a grammar only when its src/parser.c or src/scanner.c is newer
 * than the build, which an #include'd file would not make it.
 */
#define ENTRY_POINTS(name)                                                                     \
  void *tree_sitter_##name##_external_scanner_create(void) { return create(); }               \
  void tree_sitter_##name##_external_scanner_destroy(void *payload) { destroy(payload); }     \
  unsigned tree_sitter_##name##_external_scanner_serialize(void *payload, char *buffer) {    \
    return serialize(payload, buffer);                                                         \
  }                                                                                            \
  void tree_sitter_##name##_external_scanner_deserialize(void *payload, const char *buffer,  \
                                                         unsigned length) {                    \
    deserialize(payload, buffer, length);                                                      \
  }                                                                                            \
  bool tree_sitter_##name##_external_scanner_scan(void *payload, TSLexer *lexer,             \
                                                  const bool *valid_symbols) {                 \
    return scan(payload, lexer, valid_symbols);                                                \
  }

ENTRY_POINTS(gauge)
ENTRY_POINTS(gauge_concept)
