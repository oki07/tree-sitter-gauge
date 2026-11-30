/**
 * Gauge specification (.spec) and concept (.cpt) files.
 *
 * Each line is one element: a specification heading (`# ...`), a scenario
 * heading (`## ...`), a step (`* ...`) or other text.
 */
module.exports = grammar({
  name: 'gauge',

  extras: _ => [],

  rules: {
    source_file: $ => repeat(choice(
      $.spec_heading,
      $.scenario_heading,
      $.step,
      $.text,
      $._newline,
    )),

    spec_heading: _ => token(prec(2, /#([^#\r\n][^\r\n]*)?/)),

    scenario_heading: _ => token(prec(3, /##[^\r\n]*/)),

    step: _ => token(prec(2, /\*[^\r\n]*/)),

    text: _ => token(prec(1, /[^\r\n]+/)),

    _newline: _ => /\r?\n/,
  },
});
