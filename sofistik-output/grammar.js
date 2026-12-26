/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

const log = require('../grammar');

// Products, ratios and powers such as kN m, Ec/Ecm, N/mm² and m^4.
const symbol = /[A-Za-zµμ°%‰]+(?:\^[-+]?[0-9]+|[²³⁴⁵⁶2-6])?/;
const product = seq(choice('/', '*', '·', '.', ' '), symbol);

module.exports = grammar(log, {
  name: 'sofistik_output',
  externals: () => [],

  rules: {
    log_file: $ => repeat(choice(
      $.log_level,
      $.date,
      $.string_literal,
      $.number,
      $.unit,
      $.footnote,
      $.constant,
      $._word_separator,
      $.word,
    )),

    // In a report [d] means days, even immediately after a label such as t.
    unit: () => choice(
      token(prec(1, '[d]')),
      token(seq('[', choice('-', '1', symbol), repeat(product), ']')),
    ),

    // Fixed-width tables can omit the fractional digits or the leading zero.
    number: () => token(choice(
      /[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[EeDd][+-]?[0-9]+)?/,
      /10\^[+-]?[0-9]+/,
    )),
    footnote: () => /[¹²³⁰⁴-⁹]+/,

    // Page headers also use month/day/year.
    year_month_day: ($, original) => choice(
      original,
      /(?:0[1-9]|1[012])\/(?:0[1-9]|[12][0-9]|3[01])\/[0-9]{2}(?:[0-9]{2})?/,
    ),

    _word_separator: ($, original) => choice(original, '+', '*', '^'),
    word: () => token(choice(
      // Keep h-0 and t-eff intact without absorbing signs between numeric fields.
      /[A-Za-z_Α-ωϕ][A-Za-z_0-9Α-ωϕ]*(?:-[A-Za-z_0-9]+)+/,
      // Bracketed folder names in echoed Windows paths are not units.
      /[^\s"'\\\[\]]*\\[^\s"']+/,
      /[^()\[\]{}="\s,:+*^\/¹²³⁰⁴-⁹-]+/,
    )),
  },
});
