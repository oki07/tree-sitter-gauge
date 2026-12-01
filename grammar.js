/**
 * Gauge specification (.spec) files. Concept (.cpt) files have their own
 * grammar in concept/, which extends this one.
 *
 * What a line is (heading, step, table row, tags, comment) is decided by the
 * external scanner (src/scanner.c), which follows Gauge's own lexer. This
 * grammar groups the lines as Gauge's parser does: the specification from
 * its heading to the end of the file, each scenario from its heading to the
 * next scenario or teardown, and a step with the table that belongs to it.
 *
 * Lines Gauge reads but does not keep are named `ignored_...`, and table
 * rows it reads as comments are `comment`, so the tree says what each line
 * is to Gauge: a second specification heading, a step or scenario before
 * the specification heading, tags after the first of their scope (told by
 * the scanner), and a table where a data table is already defined.
 */

// choice() of the given rules that are not false.
const any = (...rules) => choice(...rules.filter(Boolean));

// The lines of a part of the file: any number of `items`, then optionally
// `next` (if given), which carries on in another state. Never empty:
// tree-sitter takes no empty rule but the start rule, so callers wrap it in
// optional().
const lines = (items, next) => next
  ? choice(seq(repeat1(items), optional(next)), next)
  : repeat1(items);

// The specification and each scenario keep their first table that belongs
// to no step, or their first `table:` line, as their data table: `d` says
// whether it has been seen. A later `table:` line is a comment to Gauge.
function dataTableRules() {
  const rules = {};
  for (const d of [0, 1]) {
    rules[`_specification_${d}`] = $ => lines(
      any(
        $._item,
        $.step,
        d && alias($._ignored_table, $.ignored_table),
        d && alias($.external_table, $.comment),
      ),
      any(
        !d && seq(choice($.data_table, $.external_table), optional($._specification_1)),
        repeat1(choice($.scenario, $.teardown)),
      ),
    );
    rules[`_scenario_${d}`] = $ => lines(
      any(
        $._item,
        $.step,
        d && alias($._ignored_table, $.ignored_table),
        d && alias($.external_table, $.comment),
      ),
      !d && seq(choice($.data_table, $.external_table), optional($._scenario_1)),
    );
  }
  return rules;
}

module.exports = grammar({
  name: 'gauge',

  extras: _ => [],

  externals: $ => [
    $._blank_start,
    $._step_blank_start,
    $._comment_start,
    $._spec_heading_start,
    $._scenario_heading_start,
    $._spec_underlined_start,
    $._scenario_underlined_start,
    $.underline,
    $.step_marker,
    $.docstring,
    $._tags_start,
    $._ignored_tags_start,
    $._tags_continuation,
    $._table_header_start,
    $._table_row_start,
    $._external_table_start,
    $._teardown_start,
    $._newline,
  ],

  rules: {
    source_file: $ => optional($._preamble),

    // Before the specification heading, Gauge ignores steps, scenario
    // headings and table headers, gives no step a table, and reads a
    // `table:` line as a comment.
    _preamble: $ => lines(
      choice(
        $.comment,
        $.blank_line,
        $._tags,
        alias($.external_table, $.comment),
        alias($.table_row, $.comment),
        alias($._bare_step, $.ignored_step),
        alias($._preamble_table, $.ignored_table),
        alias($.scenario_heading, $.ignored_heading),
        alias($._preamble_teardown, $.teardown),
      ),
      $.specification,
    ),

    specification: $ => seq($.spec_heading, optional($._specification_0)),

    ...dataTableRules(),

    scenario: $ => seq($.scenario_heading, optional($._scenario_0)),

    teardown: $ => prec.right(seq(
      $.teardown_marker,
      repeat(choice($._item, $.step, $.external_table, alias($._ignored_table, $.ignored_table))),
    )),

    _preamble_teardown: $ => prec.right(seq(
      $.teardown_marker,
      repeat(choice(
        $.comment,
        $.blank_line,
        $._tags,
        alias($.external_table, $.comment),
        alias($.table_row, $.comment),
        alias($._bare_step, $.step),
        alias($._preamble_table, $.ignored_table),
      )),
    )),

    _item: $ => choice(
      $.comment,
      $.blank_line,
      $._transparent,
      // A table row with no table open is a comment to Gauge.
      alias($.table_row, $.comment),
    ),

    // Lines that leave a step's or a table's hold on the next table row as
    // it is: tags, and a specification heading after the first.
    _transparent: $ => choice($._tags, alias($.spec_heading, $.ignored_heading)),

    _tags: $ => choice($.tags, $.ignored_tags),

    // Lines.

    comment: $ => seq($._comment_start, optional($._text), $._newline),

    blank_line: $ => seq($._blank_start, $._newline),

    // A blank line right after a step, which Gauge skips.
    _step_blank: $ => seq($._step_blank_start, $._newline),

    // The `#` or `##` of a heading is a node of its own, apart from the
    // indentation before it, so an editor's outline can show a heading as it
    // is written: its marker, then its text.
    spec_heading: $ => choice(
      seq($._spec_heading_start, $._spec_marker, optional($.heading_text), $._newline),
      seq($._spec_underlined_start, optional($.heading_text), $._newline, $.underline),
    ),

    scenario_heading: $ => choice(
      seq($._scenario_heading_start, $._scenario_marker, optional($.heading_text), $._newline),
      seq($._scenario_underlined_start, optional($.heading_text), $._newline, $.underline),
    ),

    _spec_marker: $ => alias('#', $.heading_marker),

    _scenario_marker: $ => alias('##', $.heading_marker),

    heading_text: $ => $._text,

    _step_line: $ => seq(
      $.step_marker,
      repeat(choice($.step_text, $.static_parameter, $.dynamic_parameter)),
      $._newline,
      optional($.docstring),
    ),

    step: $ => prec.right(seq(
      $._step_line,
      repeat(choice($._step_blank, $._transparent)),
      optional($.table),
    )),

    // A step that gets no table: before the specification heading.
    _bare_step: $ => prec.right(seq($._step_line, repeat($._step_blank))),

    step_text: _ => /([^"<\\\n]|\\[^\n]?)+/,

    // A parameter runs to its closing delimiter or to the end of the line.
    // Its delimiters are nodes of their own, so an editor can pair them; the
    // text between them is not. The text and the closing `>` win over a
    // step's text, which can follow an unclosed parameter.
    static_parameter: $ => prec.right(seq('"', optional($._static_parameter_text), optional('"'))),

    _static_parameter_text: _ => token(prec(1, /([^"\\\n]|\\[^\n]?)+/)),

    dynamic_parameter: $ => prec.right(seq(
      '<',
      optional($._dynamic_parameter_text),
      optional(alias(token(prec(1, '>')), '>')),
    )),

    _dynamic_parameter_text: _ => token(prec(1, /([^>\\\n]|\\[^\n]?)+/)),

    // A tags line, and the lines right under it, which Gauge adds to it.
    tags: $ => prec.right(seq(
      $._tags_start, optional($._text), $._newline,
      repeat($._tags_continuation_line),
    )),

    ignored_tags: $ => prec.right(seq(
      $._ignored_tags_start, optional($._text), $._newline,
      repeat($._tags_continuation_line),
    )),

    _tags_continuation_line: $ => seq($._tags_continuation, optional($._text), $._newline),

    external_table: $ => seq($._external_table_start, optional($._text), $._newline),

    teardown_marker: $ => seq($._teardown_start, optional($._text), $._newline),

    // A step's table. A header after tags or a heading inside it adds to it.
    table: $ => prec.right(seq(
      $.table_header,
      repeat(choice($.table_row, $.table_header, $._transparent)),
    )),

    // The data table of the specification or a scenario. A header after tags
    // or a heading inside it is a comment to Gauge, and the rows after it
    // are still this table's.
    data_table: $ => prec.right(seq(
      $.table_header,
      repeat(choice($.table_row, alias($.table_header, $.comment), $._transparent)),
    )),

    // A table where a data table is already defined: Gauge reads its rows
    // as comments.
    _ignored_table: $ => prec.right(seq(
      alias($.table_header, $.comment),
      repeat(alias($.table_row, $.comment)),
    )),

    // A table before the specification heading: Gauge drops its header and
    // reads its other rows as comments.
    _preamble_table: $ => prec.right(seq(
      alias($.table_header, $.ignored_table_header),
      repeat(alias($.table_row, $.comment)),
    )),

    table_header: $ => seq($._table_header_start, $._cells, $._newline),

    table_row: $ => seq($._table_row_start, $._cells, $._newline),

    _cells: $ => seq('|', repeat(seq(optional($._cell), '|')), optional($._cell)),

    _cell: $ => choice($.table_cell, $.table_parameter, $.table_separator),

    table_cell: _ => /([^|\\\n]|\\[^\n]?)+/,

    table_parameter: _ => token(prec(1, /[ \t]*<([^|\\\n]|\\[^\n]?)*>[ \t]*/)),

    table_separator: _ => token(prec(1, /[ \t]*-+[ \t]*/)),

    _text: _ => /[^\n]+/,
  },
});
