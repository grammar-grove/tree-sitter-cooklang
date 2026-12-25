#include "tree_sitter/parser.h"

#include <wctype.h>

enum TokenType {
    NEWLINE,
    SOFT_BREAK,
    INGREDIENT_MARKER,
    COOKWARE_MARKER,
    TIMER_MARKER,
    BRACED_NAME,
    BRACED_ALIAS,
    OPEN_BRACE,
    BLOCK_COMMENT,
};

void *tree_sitter_cooklang_external_scanner_create(void) { return NULL; }

void tree_sitter_cooklang_external_scanner_destroy(void *payload) { (void)payload; }

unsigned tree_sitter_cooklang_external_scanner_serialize(void *payload, char *buffer) {
    (void)payload;
    (void)buffer;
    return 0;
}

void tree_sitter_cooklang_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
    (void)payload;
    (void)buffer;
    (void)length;
}

static void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

// White space that does not end a line.
static bool is_blank(int32_t c) {
    return c == ' ' || c == '\t' || c == '\v' || c == '\f' || c == '\r' || c == 0xA0 || c == 0x1680 ||
           (c >= 0x2000 && c <= 0x200A) || c == 0x202F || c == 0x205F || c == 0x3000;
}

static bool is_modifier(int32_t c) { return c == '?' || c == '+' || c == '&' || c == '-'; }

// The non-ASCII punctuation likely in a recipe; anything else outside ASCII can start a word.
static bool is_wide_punctuation(int32_t c) {
    return c == 0xA1 || c == 0xA7 || c == 0xAB || c == 0xB6 || c == 0xB7 || c == 0xBB || c == 0xBF ||
           (c >= 0x2010 && c <= 0x2027) || (c >= 0x2030 && c <= 0x205E) || (c >= 0x3001 && c <= 0x303F);
}

// Control and format characters, which a word cannot hold.
static bool is_invisible(int32_t c) {
    return (c >= 0x7F && c <= 0x9F) || c == 0xAD || (c >= 0x200B && c <= 0x200F) || (c >= 0x2028 && c <= 0x202E) ||
           (c >= 0x2060 && c <= 0x206F) || c == 0xFEFF;
}

static bool starts_word(int32_t c) {
    if (c < 0x80) {
        return c > ' ' && c < 0x7F && (iswalnum(c) || c == '$' || c == '+' || c == '<' || c == '=' || c == '>' ||
                                       c == '^' || c == '`');
    }
    return !is_blank(c) && !is_wide_punctuation(c) && !is_invisible(c);
}

// Called after the `\n`: whether the next line belongs to the same paragraph. A blank line, a comment line, a section
// and `>>` metadata end it. A leading `-` or `>` that had to be read is stored in `taken`.
static bool paragraph_continues(TSLexer *lexer, int32_t *taken) {
    *taken = 0;
    while (is_blank(lexer->lookahead)) {
        advance(lexer);
    }
    if (lexer->eof(lexer) || lexer->lookahead == '\n' || lexer->lookahead == '=') {
        return false;
    }
    int32_t first = lexer->lookahead;
    if (first != '-' && first != '>') {
        return true;
    }
    advance(lexer);
    *taken = first;
    return lexer->lookahead != first;
}

// Skips the rest of a block comment after its `[`. A comment does not run over another `[-`, which keeps unterminated
// openers linear.
static bool skip_block_comment(TSLexer *lexer) {
    if (lexer->lookahead != '-') {
        return false;
    }
    advance(lexer);
    int32_t previous = 0;
    while (!lexer->eof(lexer)) {
        int32_t c = lexer->lookahead;
        advance(lexer);
        if (previous == '-' && c == ']') {
            return true;
        }
        if (previous == '[' && c == '-') {
            return false;
        }
        previous = c;
    }
    return false;
}

// Whether a `}` follows, after the `{`, on the same line. Escapes and comments hide it.
static bool closing_brace_follows(TSLexer *lexer) {
    while (!lexer->eof(lexer) && lexer->lookahead != '\n' && lexer->lookahead != '{') {
        int32_t c = lexer->lookahead;
        if (c == '}') {
            return true;
        }
        advance(lexer);
        if (c == '\\' && lexer->lookahead != '\n') {
            advance(lexer);
        } else if (c == '-' && lexer->lookahead == '-') {
            return false;
        } else if (c == '[' && lexer->lookahead == '-') {
            // an unterminated opener is plain text, but the lookahead has already passed any `}` after it
            if (!skip_block_comment(lexer)) {
                return false;
            }
        }
    }
    return false;
}

static bool closes_brace(TSLexer *lexer) {
    advance(lexer);
    return closing_brace_follows(lexer);
}

// Modifiers looked past after a marker; without a bound a run of `@` or `-` takes quadratic time.
#define MAX_MODIFIERS 8

// Reads a name, and its alias if it has one, up to the `{`, marking the end after the last visible character if `mark`
// is set. Stops at the next marker, so that the lookahead of all names together stays linear.
static bool scan_braced_name(TSLexer *lexer, bool mark) {
    bool empty = true;
    bool alias = false;
    bool empty_alias = false;
    int32_t previous = 0;
    while (!lexer->eof(lexer)) {
        int32_t c = lexer->lookahead;
        if (c == '{') {
            return !empty && closes_brace(lexer);
        }
        if (c == '@' || c == '#' || c == '~' || c == '}' || (c == '-' && previous == '-') ||
            (c == '-' && previous == '[')) {
            return false;
        }
        if (c == '|') {
            if (alias) {
                return false;
            }
            alias = true;
            empty_alias = true;
        } else if (!is_blank(c) && c != '\n') {
            empty_alias = false;
        }
        if (c == '\n') {
            advance(lexer);
            int32_t taken = 0;
            if (!paragraph_continues(lexer, &taken)) {
                return false;
            }
            // the bar belongs on the name's line, and an alias that starts on the next line is none
            if ((!alias && !taken && lexer->lookahead == '|') ||
                (empty_alias && (taken || lexer->lookahead != '{'))) {
                return false;
            }
            if (taken && !alias) {
                if (mark) {
                    lexer->mark_end(lexer);
                }
                empty = false;
            }
            previous = taken;
            continue;
        }
        advance(lexer);
        if (c == '\\' && lexer->lookahead != '\n' && !lexer->eof(lexer)) {
            advance(lexer);
        }
        // a `-` or `[` is part of the name only once it is known not to start a comment
        bool comment_start = (c == '-' && (lexer->lookahead == '-' || previous == '-')) ||
                             (c == '[' && lexer->lookahead == '-');
        if (!alias && !is_blank(c) && !comment_start) {
            if (mark) {
                lexer->mark_end(lexer);
            }
            empty = false;
        }
        previous = c;
    }
    return false;
}

// Whether the text after a marker makes it a component: modifiers, then a word, braces or a braced name.
static bool starts_component(TSLexer *lexer, int32_t marker) {
    unsigned modifiers = 0;
    while (marker != '~' && (lexer->lookahead == '?' || lexer->lookahead == '+' || lexer->lookahead == '&' ||
                             lexer->lookahead == '-' || (marker == '@' && lexer->lookahead == '@'))) {
        int32_t modifier = lexer->lookahead;
        advance(lexer);
        if (++modifiers > MAX_MODIFIERS) {
            return false;
        }
        if (modifier == '-' && lexer->lookahead == '-') {
            return false;
        }
        if (modifier == '&' && lexer->lookahead == '(') {
            while (!lexer->eof(lexer) && lexer->lookahead != '\n' && lexer->lookahead != ')' &&
                   lexer->lookahead != '(') {
                advance(lexer);
            }
            if (lexer->lookahead != ')') {
                return false;
            }
            advance(lexer);
        }
    }
    int32_t c = lexer->lookahead;
    if (marker == '~' && is_modifier(c)) {
        return false;
    }
    if (c == '{') {
        return closes_brace(lexer);
    }
    if (starts_word(c)) {
        return true;
    }
    // punctuation can only start a name that has braces
    return !is_blank(c) && c != '\n' && !lexer->eof(lexer) && scan_braced_name(lexer, false);
}

bool tree_sitter_cooklang_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    (void)payload;

    // The marker saw to it that a name sits right against it; only an alias has blanks to skip.
    bool is_alias = valid_symbols[BRACED_ALIAS] && !valid_symbols[BRACED_NAME];
    if ((is_alias || valid_symbols[BRACED_NAME]) && !valid_symbols[NEWLINE]) {
        while (is_blank(lexer->lookahead)) {
            lexer->advance(lexer, true);
        }
        int32_t first = lexer->lookahead;
        if (first != '{' && first != '|' && first != '\n' && (is_alias || !is_modifier(first))) {
            lexer->result_symbol = is_alias ? BRACED_ALIAS : BRACED_NAME;
            return scan_braced_name(lexer, true);
        }
    }

    while (is_blank(lexer->lookahead)) {
        lexer->advance(lexer, true);
    }

    if (valid_symbols[OPEN_BRACE] && lexer->lookahead == '{') {
        advance(lexer);
        lexer->mark_end(lexer);
        lexer->result_symbol = OPEN_BRACE;
        return closing_brace_follows(lexer);
    }

    int32_t c = lexer->lookahead;
    if (c == '\n' && (valid_symbols[NEWLINE] || valid_symbols[SOFT_BREAK])) {
        advance(lexer);
        lexer->mark_end(lexer);
        int32_t taken = 0;
        bool soft = valid_symbols[SOFT_BREAK] && paragraph_continues(lexer, &taken);
        lexer->result_symbol = soft ? SOFT_BREAK : NEWLINE;
        return soft || valid_symbols[NEWLINE];
    }

    if ((c == '@' && valid_symbols[INGREDIENT_MARKER]) || (c == '#' && valid_symbols[COOKWARE_MARKER]) ||
        (c == '~' && valid_symbols[TIMER_MARKER])) {
        advance(lexer);
        lexer->mark_end(lexer);
        lexer->result_symbol = c == '@' ? INGREDIENT_MARKER : c == '#' ? COOKWARE_MARKER : TIMER_MARKER;
        return starts_component(lexer, c);
    }

    if (c == '[' && valid_symbols[BLOCK_COMMENT]) {
        lexer->result_symbol = BLOCK_COMMENT;
        advance(lexer);
        return skip_block_comment(lexer);
    }

    return false;
}
