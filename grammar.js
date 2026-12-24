const PREC = {
  step: 2,
  modifier: 3,
  amount: 4,
  multiword: 10,
  quantity: 11,
};

export default grammar({
  name: "cooklang",

  externals: ($) => [$._newline],

  conflicts: ($) => [
    [$.name, $._single_name],
    [$._integer, $._digit],
    [$._fractional, $._number],
    [$._unreserved_symbol, $._symbol],
    [$.comment, $._alphabetic],
    [$.metadata, $.metadata], // TODO: is this really necessary?
  ],

  rules: {
    recipe: ($) => seq(optional(seq($.frontmatter, $._newline)), repeat(seq($._line, $._newline)), optional($._line)),

    // A YAML block is only recognised as the first thing in the file. ~keep
    frontmatter: (_) => token(prec(1, /---[ \t]*\r?\n(([^-\r\n].*|-([^-\r\n].*)?|--([^-\r\n].*)?)?\r?\n)*---/)),

    _line: ($) => choice($.metadata, $.step, $.comment, $.block_comment),

    _alphabetic: ($) => choice(/\p{L}/, /\p{M}/, "-"), // NOTE: "-" is not in the official grammar.

    metadata: ($) =>
      seq(">>", choice($._word, $._multiword), ":", $._whitespace, choice($._text_item, $._number, $.amount)),
    step: ($) => repeat1(prec.left(PREC.step, choice($._text_item, $.ingredient, $.cookware, $.timer))),
    comment: ($) => seq("-", "-", /.*/),
    block_comment: ($) => seq("[-", /[^-]*-+(?:[^]-][^-]*-+)*/, "]"),

    ingredient: ($) =>
      choice(
        prec.left(
          PREC.modifier,
          seq("@", optional($.name), "{", repeat($._whitespace), optional($.amount), repeat($._whitespace), "}"),
        ),
        // Without braces the name is one word; `{` anywhere later on the same item wins. ~keep
        prec.dynamic(-1, seq("@", alias($._single_name, $.name))),
      ),
    cookware: ($) =>
      choice(
        prec.left(
          PREC.modifier,
          seq("#", optional($.name), "{", repeat($._whitespace), optional($.amount), repeat($._whitespace), "}"),
        ),
        // Without braces the name is one word; `{` anywhere later on the same item wins. ~keep
        prec.dynamic(-1, seq("#", alias($._single_name, $.name))),
      ),
    timer: ($) =>
      prec.left(
        PREC.modifier,
        seq("~", optional($.name), "{", repeat($._whitespace), optional($.amount), repeat($._whitespace), "}"),
      ),

    // "%" will soon be changed to "*".
    // Ref: https://github.com/cooklang/spec/blob/main/EBNF.md
    name: ($) =>
      prec.right(seq($._name_word, repeat(seq(repeat1($._whitespace), $._name_word)), repeat($._whitespace))),
    _single_name: ($) => $._name_word,
    _name_word: (_) => /([^\s\p{P}\p{Z}\p{C}~]|-)+/,
    amount: ($) =>
      prec.left(
        PREC.amount,
        choice($.quantity, seq($.quantity, repeat($._whitespace), "%", repeat($._whitespace), $.units)),
      ),
    quantity: ($) => prec(PREC.quantity, choice($._number, $._multiword)),
    units: ($) => choice($._word, $._multiword, $._punctuation),

    _multiword: ($) => seq(repeat1(prec.left(PREC.multiword, seq($._word, repeat1($._whitespace)))), optional($._word)),
    _word: ($) => repeat1(choice($._alphabetic, $._digit, $._unreserved_symbol)),
    _text_item: ($) => repeat1(choice($._alphabetic, $._digit, $._symbol, $._punctuation, $._whitespace)),

    _number: ($) => choice($._integer, $._fractional, $._decimal),
    _fractional: ($) => seq($._integer, repeat($._whitespace), "/", repeat($._whitespace), $._integer),
    _decimal: ($) => seq($._integer, ".", $._integer),
    _integer: ($) => choice($._zero, seq($._non_zero_digit, repeat($._digit))),
    _digit: ($) => choice($._zero, $._non_zero_digit),
    _non_zero_digit: ($) => /[1-9]/,
    _zero: ($) => "0",

    _whitespace: ($) => choice(/\p{Zs}/, /\u0009/),
    _punctuation: ($) => choice(/\p{P}/),
    _unreserved_symbol: ($) => choice(/\p{S}/), // TODO: remove bad symbol
    _symbol: ($) => choice(/\p{S}/),
  },
});
