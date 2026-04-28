/*
  Flex lexer for the SQL subset.
  Compatible with older Flex (2.5.4) on Windows.

  Note: this scanner is non-reentrant (global state). The C wrapper preserves
  the existing lexer_init/lexer_next/lexer_peek interface used by the parser.
*/

%option noyywrap

%{
#include "token.h"

#include <stddef.h>

/* Exported token/result state for the C wrapper. */
Token g_sql_token;
int g_sql_line = 1;
int g_sql_col = 1;
int g_sql_tok_line = 1;
int g_sql_tok_col = 1;

void lexer_flex_reset_position(void) {
    g_sql_line = 1;
    g_sql_col = 1;
    g_sql_tok_line = 1;
    g_sql_tok_col = 1;
}

static void update_pos(const char* text, int len) {
    for (int i = 0; i < len; i++) {
        char c = text[i];
        if (c == '\n') {
            g_sql_line++;
            g_sql_col = 1;
        } else {
            g_sql_col++;
        }
    }
}

/* Called before every rule action (old Flex 2.5.4 compatible). */
#define YY_USER_ACTION { \
    g_sql_tok_line = g_sql_line; \
    g_sql_tok_col  = g_sql_col; \
    update_pos(yytext, yyleng); \
}

static int emit(TokenType type) {
    g_sql_token.type = type;
    g_sql_token.start = yytext;
    g_sql_token.length = (size_t)yyleng;
    g_sql_token.line = g_sql_tok_line;
    g_sql_token.col = g_sql_tok_col;
    return (int)type;
}

%}

WS              [ \t\r\n]+
IDENT_START     [A-Za-z_]
IDENT_CONT      [A-Za-z0-9_\.\-\/\\]
IDENT           {IDENT_START}{IDENT_CONT}*
NUMBER          [0-9]+(\.[0-9]+)?
STRING          \'([^\\\'\n]|\\.)*\'
BADSTRING       \'([^\\\'\n]|\\.)*

%%

{WS}                { /* skip */ }

"SELECT"            { return emit(TOK_SELECT); }
"FROM"              { return emit(TOK_FROM); }
"WHERE"             { return emit(TOK_WHERE); }
"INNER"             { return emit(TOK_INNER); }
"LEFT"              { return emit(TOK_LEFT); }
"RIGHT"             { return emit(TOK_RIGHT); }
"FULL"              { return emit(TOK_FULL); }
"OUTER"             { return emit(TOK_OUTER); }
"JOIN"              { return emit(TOK_JOIN); }
"ON"                { return emit(TOK_ON); }

"*"                 { return emit(TOK_STAR); }
","                 { return emit(TOK_COMMA); }
";"                 { return emit(TOK_SEMICOLON); }

"!="                { return emit(TOK_OP_NE); }
">="                { return emit(TOK_OP_GE); }
"<="                { return emit(TOK_OP_LE); }
"="                 { return emit(TOK_OP_EQ); }
">"                 { return emit(TOK_OP_GT); }
"<"                 { return emit(TOK_OP_LT); }

{STRING}            { return emit(TOK_STRING); }
{BADSTRING}         { return emit(TOK_INVALID); }
{NUMBER}            { return emit(TOK_NUMBER); }
{IDENT}             { return emit(TOK_IDENT); }

<<EOF>>             {
                        g_sql_token.type = TOK_EOF;
                        g_sql_token.start = yytext;
                        g_sql_token.length = 0;
                        g_sql_token.line = g_sql_line;
                        g_sql_token.col = g_sql_col;
                        return (int)TOK_EOF;
                    }

.                   { return emit(TOK_INVALID); }

%%
