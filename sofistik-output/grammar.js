/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

const log = require('../grammar');

// Products, ratios and powers such as kN m, Ec/Ecm, N/mm² and m^4.
const symbol = /[A-Za-zµμ°%‰]+(?:\^[-+]?[0-9]+|[²³⁴⁵⁶2-6])?/;
const join = choice('/', '*', '·', '.', ' ');
const product = seq(join, choice(symbol, seq('(', symbol, repeat(seq(join, symbol)), ')')));
const diagnostic = kind => token(seq(/\+{3,}[ \t]+/, kind));

module.exports = grammar(log, {
  name: 'sofistik_output',
  externals: () => [],

  rules: {
    log_file: $ => repeat(choice(
      $.program_marker,
      $.program_banner,
      $.report_file,
      $.version,
      $.page_label,
      $.table_header,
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

    // Keep these tokens line-local. The page number, date and first value
    // after a heading still use the ordinary numeric and date rules.
    program_marker: () => token(choice(
      /[+-]PROG/,
      /\*{3}[ \t]+(?:Start|Stop)[ \t]*:[ \t]*(?:Program|Programm)/,
    )),
    program_banner: () => /[A-Z][A-Z0-9_]{1,15}[ \t]+-[ \t]+[^\r\n:]+[ \t]+V[ \t]+[0-9]{4}-[0-9]+(?:\.[0-9]+)+/,
    // A project prefix such as [d] is part of the filename on these lines.
    report_file: () => /(?:Output on file|Project data base)[ \t]+[^\r\n]+\.(?:plb|cdb|PLB|CDB)/,
    version: () => /[0-9]{4}-[0-9]+(?:\.[0-9]+)+/,
    page_label: () => /(?:Page|Seite)[ \t]*:/,
    table_header: () => token(seq(
      /(?:Grp[ \t]+(?:Mat|active)|CS[ \t]+Type|LC[ \t]+active)/,
      repeat1(/[ \t]+[A-Za-zΑ-ωϕ][A-Za-z0-9_Α-ωϕ-]*/),
    )),
    warn: ($, original) => choice(original, diagnostic(/(?:warning|Warning|WARNING|Warnung|WARNUNG)/)),
    error: ($, original) => choice(original, diagnostic(/(?:error|Error|ERROR|Fehler|FEHLER)/)),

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
