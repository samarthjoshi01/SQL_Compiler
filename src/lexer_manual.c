#include "lexer.h"

#include <ctype.h>
#include <stddef.h>
#include <string.h>

static int is_ident_start(char c) {
    return (c == '_') || isalpha((unsigned char)c);
}

static int is_ident_cont(char c) {
    return (c == '_') || isalnum((unsigned char)c) || c == '.' || c == '-' || c == '/' || c == '\\';
}

static char peek_ch(const Lexer* lexer) {
    if (lexer->pos >= lexer->length) {
        return '\0';
    }
    return lexer->input[lexer->pos];
}

static char advance_ch(Lexer* lexer) {
    char c = peek_ch(lexer);
    if (c == '\0') {
        return c;
    }
    lexer->pos++;
    if (c == '\n') {
        lexer->line++;
        lexer->col = 1;
    } else {
        lexer->col++;
    }
    return c;
}

static int ascii_ieq_n(const char* a, const char* b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (tolower(ca) != tolower(cb)) {
            return 0;
        }
    }
    return 1;
}

static Token make_token(Lexer* lexer, TokenType type, const char* start, size_t length, int line, int col) {
    (void)lexer;
    Token t;
    t.type = type;
    t.start = start;
    t.length = length;
    t.line = line;
    t.col = col;
    return t;
}

void lexer_init(Lexer* lexer, const char* input) {
    lexer->input = input;
    lexer->length = strlen(input);
    lexer->pos = 0;
    lexer->line = 1;
    lexer->col = 1;

    lexer->scanner = NULL;
    lexer->buffer_state = NULL;
    lexer->has_peek = 0;
    lexer->tok_line = 1;
    lexer->tok_col = 1;
}

void lexer_destroy(Lexer* lexer) {
    (void)lexer;
}

static void skip_ws(Lexer* lexer) {
    for (;;) {
        char c = peek_ch(lexer);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance_ch(lexer);
            continue;
        }
        break;
    }
}

static TokenType keyword_or_ident(const char* start, size_t length) {
    if (length == 6 && ascii_ieq_n(start, "SELECT", 6)) return TOK_SELECT;
    if (length == 4 && ascii_ieq_n(start, "FROM", 4)) return TOK_FROM;
    if (length == 5 && ascii_ieq_n(start, "WHERE", 5)) return TOK_WHERE;
    if (length == 5 && ascii_ieq_n(start, "INNER", 5)) return TOK_INNER;
    if (length == 4 && ascii_ieq_n(start, "LEFT", 4)) return TOK_LEFT;
    if (length == 5 && ascii_ieq_n(start, "RIGHT", 5)) return TOK_RIGHT;
    if (length == 4 && ascii_ieq_n(start, "FULL", 4)) return TOK_FULL;
    if (length == 5 && ascii_ieq_n(start, "OUTER", 5)) return TOK_OUTER;
    if (length == 4 && ascii_ieq_n(start, "JOIN", 4)) return TOK_JOIN;
    if (length == 2 && ascii_ieq_n(start, "ON", 2)) return TOK_ON;
    return TOK_IDENT;
}

Token lexer_next(Lexer* lexer) {
    skip_ws(lexer);

    int line = lexer->line;
    int col = lexer->col;
    const char* start = lexer->input + lexer->pos;
    char c = peek_ch(lexer);

    if (c == '\0') {
        return make_token(lexer, TOK_EOF, start, 0, line, col);
    }

    // Punctuation / operators
    if (c == '*') {
        advance_ch(lexer);
        return make_token(lexer, TOK_STAR, start, 1, line, col);
    }
    if (c == ',') {
        advance_ch(lexer);
        return make_token(lexer, TOK_COMMA, start, 1, line, col);
    }
    if (c == ';') {
        advance_ch(lexer);
        return make_token(lexer, TOK_SEMICOLON, start, 1, line, col);
    }
    if (c == '!') {
        advance_ch(lexer);
        if (peek_ch(lexer) == '=') {
            advance_ch(lexer);
            return make_token(lexer, TOK_OP_NE, start, 2, line, col);
        }
        return make_token(lexer, TOK_INVALID, start, 1, line, col);
    }
    if (c == '=') {
        advance_ch(lexer);
        return make_token(lexer, TOK_OP_EQ, start, 1, line, col);
    }
    if (c == '>') {
        advance_ch(lexer);
        if (peek_ch(lexer) == '=') {
            advance_ch(lexer);
            return make_token(lexer, TOK_OP_GE, start, 2, line, col);
        }
        return make_token(lexer, TOK_OP_GT, start, 1, line, col);
    }
    if (c == '<') {
        advance_ch(lexer);
        if (peek_ch(lexer) == '=') {
            advance_ch(lexer);
            return make_token(lexer, TOK_OP_LE, start, 2, line, col);
        }
        return make_token(lexer, TOK_OP_LT, start, 1, line, col);
    }

    // String literal: '...'
    if (c == '\'') {
        advance_ch(lexer);
        for (;;) {
            char d = peek_ch(lexer);
            if (d == '\0' || d == '\n') {
                // Unterminated string
                return make_token(lexer, TOK_INVALID, start, (size_t)((lexer->input + lexer->pos) - start), line, col);
            }
            if (d == '\\') {
                advance_ch(lexer);
                if (peek_ch(lexer) != '\0') {
                    advance_ch(lexer);
                }
                continue;
            }
            if (d == '\'') {
                advance_ch(lexer);
                break;
            }
            advance_ch(lexer);
        }
        size_t len = (size_t)((lexer->input + lexer->pos) - start);
        return make_token(lexer, TOK_STRING, start, len, line, col);
    }

    // Number
    if (isdigit((unsigned char)c)) {
        advance_ch(lexer);
        while (isdigit((unsigned char)peek_ch(lexer))) {
            advance_ch(lexer);
        }
        if (peek_ch(lexer) == '.') {
            advance_ch(lexer);
            while (isdigit((unsigned char)peek_ch(lexer))) {
                advance_ch(lexer);
            }
        }
        size_t len = (size_t)((lexer->input + lexer->pos) - start);
        return make_token(lexer, TOK_NUMBER, start, len, line, col);
    }

    // Identifier / keyword / path-ish
    if (is_ident_start(c)) {
        advance_ch(lexer);
        while (is_ident_cont(peek_ch(lexer))) {
            advance_ch(lexer);
        }
        size_t len = (size_t)((lexer->input + lexer->pos) - start);
        TokenType type = keyword_or_ident(start, len);
        return make_token(lexer, type, start, len, line, col);
    }

    // Unknown
    advance_ch(lexer);
    return make_token(lexer, TOK_INVALID, start, 1, line, col);
}

Token lexer_peek(Lexer* lexer) {
    size_t saved_pos = lexer->pos;
    int saved_line = lexer->line;
    int saved_col = lexer->col;
    Token t = lexer_next(lexer);
    lexer->pos = saved_pos;
    lexer->line = saved_line;
    lexer->col = saved_col;
    return t;
}
