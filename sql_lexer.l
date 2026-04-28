/*
  Lex/Flex reference lexer for the project.
  Not required for building this repo on Windows.
*/

%{
#include "token.h"
/* If you generate with flex, you would return token types and set yylval/yytext. */
%}

%option noyywrap

WS              [ \t\r\n]+
IDENT_START     [A-Za-z_]
IDENT_CONT      [A-Za-z0-9_\.\-\/\\]
IDENT           {IDENT_START}{IDENT_CONT}*
NUMBER          [0-9]+(\.[0-9]+)?
STRING          \'([^\']|\\\')*\'

%%

{WS}            ;

"SELECT"        return TOK_SELECT;
"FROM"          return TOK_FROM;
"WHERE"         return TOK_WHERE;
"INNER"         return TOK_INNER;
"JOIN"          return TOK_JOIN;
"ON"            return TOK_ON;

"*"             return TOK_STAR;
","             return TOK_COMMA;
";"             return TOK_SEMICOLON;

"!="            return TOK_OP_NE;
">="            return TOK_OP_GE;
"<="            return TOK_OP_LE;
"="             return TOK_OP_EQ;
">"             return TOK_OP_GT;
"<"             return TOK_OP_LT;

{NUMBER}        return TOK_NUMBER;
{STRING}        return TOK_STRING;
{IDENT}         return TOK_IDENT;

.               return TOK_INVALID;

%%
