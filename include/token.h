#pragma once

#include <stddef.h>

typedef enum TokenType {
    TOK_EOF = 0,
    TOK_INVALID,

    TOK_SELECT,
    TOK_FROM,
    TOK_WHERE,

    TOK_INNER,
    TOK_LEFT,
    TOK_RIGHT,
    TOK_FULL,
    TOK_OUTER,
    TOK_JOIN,
    TOK_ON,

    TOK_STAR,
    TOK_COMMA,
    TOK_SEMICOLON,

    TOK_OP_EQ,
    TOK_OP_NE,
    TOK_OP_LT,
    TOK_OP_LE,
    TOK_OP_GT,
    TOK_OP_GE,

    TOK_IDENT,
    TOK_NUMBER,
    TOK_STRING
} TokenType;

typedef struct Token {
    TokenType type;
    const char* start;
    size_t length;
    int line;
    int col;
} Token;

const char* token_type_name(TokenType type);
