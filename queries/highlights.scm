(frontmatter) @markup.raw.block
(metadata) @attribute
(section) @markup.heading
(note) @markup.quote

(ingredient) @punctuation.special
(cookware) @punctuation.special
(timer) @punctuation.special

(ingredient (name) @variable)
(cookware (name) @type)
(timer (name) @label)
(alias) @string
(modifier) @keyword.modifier
(fixed) @keyword.modifier
(preparation) @comment.documentation

(quantity) @number
(units) @string.special
(escape) @string.escape
(hard_break) @string.escape

(comment) @comment
(block_comment) @comment
