#include "token.h"

const char* token_type_name(TokenType type) {
    switch (type) {
        case TOK_EOF: return "EOF";
        case TOK_INVALID: return "INVALID";
        case TOK_SELECT: return "SELECT";
        case TOK_FROM: return "FROM";
        case TOK_WHERE: return "WHERE";
        case TOK_INNER: return "INNER";
        case TOK_LEFT: return "LEFT";
        case TOK_RIGHT: return "RIGHT";
        case TOK_FULL: return "FULL";
        case TOK_OUTER: return "OUTER";
        case TOK_JOIN: return "JOIN";
        case TOK_ON: return "ON";
        case TOK_STAR: return "*";
        case TOK_COMMA: return ",";
        case TOK_SEMICOLON: return ";";
        case TOK_OP_EQ: return "=";
        case TOK_OP_NE: return "!=";
        case TOK_OP_LT: return "<";
        case TOK_OP_LE: return "<=";
        case TOK_OP_GT: return ">";
        case TOK_OP_GE: return ">=";
        case TOK_IDENT: return "IDENT";
        case TOK_NUMBER: return "NUMBER";
        case TOK_STRING: return "STRING";
        default: return "(unknown)";
    }
}
