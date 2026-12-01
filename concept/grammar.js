/**
 * Gauge concept (.cpt) files.
 *
 * Gauge reads a concept file with the lexer of specifications, so this
 * grammar extends the specification grammar and shares its external scanner
 * (src/scanner.c is a link to ../../src/scanner.c) and its rules for a line.
 * Only the grouping differs, which follows Gauge's concept parser
 * (parser/conceptParser.go):
 *
 * - A `#` heading, or a line underlined with `=`, opens a concept. Another
 *   such heading before the concept's first step is ignored, and the steps
 *   after it are the open concept's.
 * - A table belongs to the step right above it. Blank lines right after a
 *   step and scenario headings leave the step's hold on it as it is; any
 *   other line ends it.
 * - Tags, `table:` and `___` lines are comments; a scenario heading is
 *   ignored.
 *
 * Lines Gauge reads but does not keep are named `ignored_...`: a step or a
 * table before the first concept heading, a heading the parser skips, and a
 * table that belongs to no step.
 */

const spec = require('../grammar');

module.exports = grammar(spec, {
  name: 'gauge_concept',

  rules: {
    source_file: $ => seq(
      repeat(choice(
        $._comment_line,
        alias($._bare_step, $.ignored_step),
        $._ignored_lines,
      )),
      repeat($.concept),
      optional(alias($._stepless_concept, $.concept)),
    ),

    concept: $ => seq(
      $._concept_start,
      $.step,
      repeat(choice($.step, $._comment_line, $._ignored_lines)),
    ),

    // A concept with no step can only be the file's last: a heading before
    // the first step is skipped.
    _stepless_concept: $ => $._concept_start,

    _concept_start: $ => seq(
      $.concept_heading,
      repeat(choice(
        $._comment_line,
        $._ignored_lines,
        alias($._skipped_concept_heading, $.ignored_heading),
      )),
    ),

    // Gauge reads the heading as a step: its text with its parameters.
    concept_heading: $ => choice(
      seq($._spec_heading_start, $._spec_marker, repeat($._heading_part), $._newline),
      seq($._spec_underlined_start, repeat($._heading_part), $._newline, $.underline),
    ),

    _heading_part: $ => choice($.heading_text, $.static_parameter, $.dynamic_parameter),

    heading_text: _ => /([^"<\\\n]|\\[^\n]?)+/,

    // Lines Gauge makes comments of.
    _comment_line: $ => choice(
      $.comment,
      $.blank_line,
      alias($._tags_line, $.comment),
      alias($.external_table, $.comment),
      alias($.teardown_marker, $.comment),
    ),

    _tags_line: $ => seq(
      choice($._tags_start, $._ignored_tags_start, $._tags_continuation),
      optional($._text),
      $._newline,
    ),

    // Lines Gauge drops wherever they are.
    _ignored_lines: $ => choice(
      $._transparent,
      alias($._unowned_table, $.ignored_table),
      alias($.table_row, $.ignored_table_row),
    ),

    // A scenario heading: Gauge reports it and keeps its state, so a step
    // keeps its hold on the table under it.
    _transparent: $ => alias($._scenario_heading_line, $.ignored_heading),

    _scenario_heading_line: $ => choice(
      seq($._scenario_heading_start, $._scenario_marker, optional($._text), $._newline),
      seq($._scenario_underlined_start, optional($._text), $._newline, $.underline),
    ),

    _skipped_concept_heading: $ => choice(
      seq($._spec_heading_start, $._spec_marker, optional($._text), $._newline),
      seq($._spec_underlined_start, optional($._text), $._newline, $.underline),
    ),

    // A table where no step holds one.
    _unowned_table: $ => prec.right(seq(
      alias($.table_header, $.ignored_table_header),
      repeat(alias($.table_row, $.ignored_table_row)),
    )),
  },
});
