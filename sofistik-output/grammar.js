/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

const log = require('../grammar');

// Products, ratios and powers such as kN m, Ec/Ecm, N/mm² and m^4.
const symbol = /[A-Za-zµμ°%‰]+(?:\^[-+]?[0-9]+|[²³⁴⁵⁶2-6])?/;
const join = choice('/', '*', '·', '.', ' ');
const product = seq(join, choice(symbol, seq('(', symbol, repeat(seq(join, symbol)), ')')));
const diagnostic = kind => token(seq(/\+{3,}[ \t]+/, kind));

// Fill each group before starting the next. A flat repeat makes Tree-sitter
// revisit every field of a large table after changing one cell.
const group = value => prec.right(seq(value, ...Array.from({ length: 7 }, () => optional(value))));

// Keep ordinary rows flat. Only fields beyond the first two groups need
// repeat nodes, which also bound the cost of editing unusually wide rows.
function lineFields($, remaining = 16) {
  if (remaining === 1) return seq($._field, repeat($._fields));
  return seq($._field, optional(lineFields($, remaining - 1)));
}

module.exports = grammar(log, {
  name: 'sofistik_output',
  externals: () => [],
  inline: $ => [$._word_separator],
  extras: () => [/[^\S\r\n]+/],

  rules: {
    // Keep an edit in a long result table local to the changed row.
    log_file: $ => repeat($.line_group),
    line_group: $ => group($._rows),
    _rows: $ => group($._row),
    _row: $ => choice($._newline, prec.right(seq($.line, optional($._newline)))),
    _newline: () => /\r\n?|\n/,
    line: $ => prec.right(lineFields($)),
    _fields: $ => group($._field),
    _field: $ => choice(
      $.program_marker,
      $.program_banner,
      $.report_file,
      $.version,
      $.page,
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
    ),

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
    page: $ => prec.right(seq($.page_label, optional($.page_number))),
    page_label: () => /(?:Page|Seite)[ \t]*:/,
    page_number: () => token(prec(1, /[0-9]+/)),
    // Match column labels only. The first unit or numeric cell ends the header.
    table_header: () => token(choice(
      seq(
        choice(
          /(?:Grp[ \t]+(?:Mat|active)|CS[ \t]+Type|LC[ \t]+active)/,
          /(?:Grp|Mat|SNo)[ \t]+Tot(?:Length|Area|Volume|Mass)/,
          /(?:NODE|BEAM|QUAD)[ \t]+Act[ \t]+LC/,
        ),
        repeat1(/[ \t]+[A-Za-zΑ-ωϕ][A-Za-z0-9_Α-ωϕ.-]*/),
      ),
      /percentage[ \t]+elements[ \t]+\*loadcases[ \t]+total[ \t]+iterations/,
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
