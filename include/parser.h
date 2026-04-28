#pragma once

#include "ast.h"
#include "lexer.h"

typedef struct ParseError {
    int line;
    int col;
    char message[256];
} ParseError;

typedef struct Parser {
    Lexer lexer;
    Token current;
    ParseError error;
    int has_error;
} Parser;

void parser_init(Parser* parser, const char* input);
Query* parse_query(Parser* parser);
