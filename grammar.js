/**
 * @file Cooklang grammar for tree-sitter
 * @author addcninblue
 * @license MIT
 * @see {@link https://github.com/cooklang/spec/blob/main/EBNF.md|Cooklang EBNF}
 */

/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

// A word, as a component without braces takes it: no white space and no punctuation other than a single `-`, so that
// `--` still starts a comment.
const WORD = /(-?[^\s\p{P}\p{Z}\p{C}~|\-])+-?/;

/**
 * Chunks of free text. `-` and `[` are tokens of their own so that `--` and `[-` can start a comment.
 *
 * @param {RuleOrLiteral} chunk
 */
function text(chunk) {
  return prec.right(repeat1(choice(chunk, "-", "[")));
}

export default grammar({
  name: "cooklang",

  externals: ($) => [
    $._newline,
    $._soft_break,
    $._ingredient_marker,
    $._cookware_marker,
    $._timer_marker,
    $._braced_name,
    $._braced_alias,
    $._open_brace,
    $.block_comment,
  ],

  // A newline is not an extra: it ends a block, or continues a paragraph.
  extras: ($) => [/[\t\v\f\r\p{Zs}]/, $.comment, $.block_comment],

  rules: {
    recipe: ($) =>
      seq(
        repeat($._newline),
        optional(seq($.frontmatter, repeat($._newline))),
        repeat(seq($._block, repeat1($._newline))),
        optional($._block),
      ),

    // A YAML block is only recognised as the first thing in the file.
    frontmatter: (_) => token(prec(4, /---[ \t]*\r?\n(([^-\r\n].*|-([^-\r\n].*)?|--([^-\r\n].*)?)?\r?\n)*---/)),

    _block: ($) => choice($.metadata, $.section, $.note, $.step),

    comment: (_) => token(prec(1, /--[^\n]*/)),

    // The deprecated one-line form, `>> key: value`.
    metadata: ($) => seq(alias(token(prec(3, ">>")), ">>"), optional($.key), optional(seq(":", optional($.value)))),
    key: (_) => text(/[^:\s\-\[]+/),
    value: (_) => text(/[^\s\-\[]+/),

    // `= Name` or `== Name ==`.
    section: ($) =>
      prec.right(
        seq(alias(token(prec(2, /=+/)), "="), repeat(choice(alias($._section_name, $.name), alias(/=+/, "=")))),
      ),
    _section_name: (_) => text(/[^=\s\-\[]+/),

    // A paragraph starting with `>`; it holds no components.
    note: ($) =>
      prec.right(
        seq(
          alias(token(prec(2, ">")), ">"),
          repeat(choice(/[^\\\s\-\[]+/, "-", "[", "\\", $.escape, $.hard_break, $._soft_break)),
        ),
      ),

    // A paragraph of text and components.
    step: ($) => prec.right(seq($._step_item, repeat(choice($._step_item, $._soft_break)))),
    _step_item: ($) =>
      choice(
        $.ingredient,
        $.cookware,
        $.timer,
        $.escape,
        $.hard_break,
        /[^@#~\\\n\-\[\t\v\f\r \p{Zs}]+/,
        "-",
        "[",
        // A `\\` with nothing after it, and a marker that starts no component, are text.
        "\\",
        "@",
        "#",
        "~",
      ),

    escape: (_) => token(/\\[^\r\n]/),
    hard_break: (_) => token(/\\\r?\n/),

    ingredient: ($) =>
      prec.right(
        seq(
          alias($._ingredient_marker, "@"),
          repeat(choice($.modifier, alias($._recipe_modifier, $.modifier))),
          $._component,
          optional($.preparation),
        ),
      ),
    cookware: ($) => seq(alias($._cookware_marker, "#"), repeat($.modifier), $._component),
    timer: ($) => seq(alias($._timer_marker, "~"), $._component),

    // A braced name of any length, or a single word without braces.
    _component: ($) =>
      choice(
        seq(
          optional(seq(alias($._braced_name, $.name), optional(seq("|", optional(alias($._braced_alias, $.alias)))))),
          // a name may end its line
          optional($._soft_break),
          alias($._open_brace, "{"),
          optional($.amount),
          "}",
        ),
        alias(token.immediate(WORD), $.name),
      ),

    // `?` marks a component optional; `&`, `+` and `-` are cooklang-rs extensions.
    modifier: (_) => token.immediate(prec(1, /[?+\-]|&(\([^()\n]*\))?/)),
    _recipe_modifier: (_) => token.immediate(prec(1, "@")),

    // Ends at the first `)`. A third `(` is left out, which keeps unterminated openers linear.
    preparation: (_) => token.immediate(prec(2, /\([^()\n]*(\([^()\n]*)?\)/)),

    amount: ($) =>
      choice(
        seq(optional(alias("=", $.fixed)), $.quantity, optional(seq("%", optional($.units)))),
        // only after the fixing `=` can a quantity start with another
        seq(alias("=", $.fixed), alias($._equals_quantity, $.quantity), optional(seq("%", optional($.units)))),
        seq(optional(alias("=", $.fixed)), "%", optional($.units)),
        alias("=", $.fixed),
      ),
    quantity: ($) => prec.right(seq(choice(/[^=%}\s\-\[\\]+/, "-", "[", $.escape), repeat($._quantity_rest))),
    _equals_quantity: ($) => prec.right(seq("=", repeat($._quantity_rest))),
    _quantity_rest: ($) => choice(/[^%}\s\-\[\\]+/, "-", "[", "=", $.escape),
    units: ($) => prec.right(repeat1(choice(/[^}\s\-\[\\]+/, "-", "[", $.escape))),
  },
});
