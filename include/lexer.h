#pragma once

#include "token.h"

typedef struct Lexer {
    const char* input;
    size_t length;
    size_t pos;
    int line;
    int col;

    /* Flex-backed implementation state (used by src/lexer.c). */
    void* scanner;
    void* buffer_state;
    int has_peek;
    Token peek;
    int tok_line;
    int tok_col;
} Lexer;

void lexer_init(Lexer* lexer, const char* input);
void lexer_destroy(Lexer* lexer);
Token lexer_next(Lexer* lexer);
Token lexer_peek(Lexer* lexer);
