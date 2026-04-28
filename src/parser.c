#include "parser.h"

#include "token.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Forward declared helper implemented in ast.c
char* ast_dup_token_text(const char* start, size_t length);

static void set_error(Parser* parser, const Token* t, const char* message) {
    parser->has_error = 1;
    parser->error.line = t->line;
    parser->error.col = t->col;
    strncpy(parser->error.message, message, sizeof(parser->error.message) - 1);
    parser->error.message[sizeof(parser->error.message) - 1] = '\0';
}

static void advance(Parser* parser) {
    parser->current = lexer_next(&parser->lexer);
}

static int check(Parser* parser, TokenType type) {
    return parser->current.type == type;
}

static int match(Parser* parser, TokenType type) {
    if (check(parser, type)) {
        advance(parser);
        return 1;
    }
    return 0;
}

static int consume(Parser* parser, TokenType type, const char* message) {
    if (check(parser, type)) {
        advance(parser);
        return 1;
    }
    set_error(parser, &parser->current, message);
    return 0;
}

static CompareOp parse_op(Parser* parser) {
    if (match(parser, TOK_OP_EQ)) return OP_EQ;
    if (match(parser, TOK_OP_NE)) return OP_NE;
    if (match(parser, TOK_OP_LT)) return OP_LT;
    if (match(parser, TOK_OP_LE)) return OP_LE;
    if (match(parser, TOK_OP_GT)) return OP_GT;
    if (match(parser, TOK_OP_GE)) return OP_GE;
    set_error(parser, &parser->current, "Expected comparison operator (=, !=, <, <=, >, >=)");
    return OP_EQ;
}

static int add_select_column(Query* q, char* col) {
    char** next = (char**)realloc(q->select_columns, (q->select_count + 1) * sizeof(char*));
    if (!next) {
        free(col);
        return 0;
    }
    q->select_columns = next;
    q->select_columns[q->select_count++] = col;
    return 1;
}

static int parse_select_list(Parser* parser, Query* q) {
    if (match(parser, TOK_STAR)) {
        q->select_all = true;
        return 1;
    }

    if (!check(parser, TOK_IDENT)) {
        set_error(parser, &parser->current, "Expected '*' or column name after SELECT");
        return 0;
    }

    for (;;) {
        if (!check(parser, TOK_IDENT)) {
            set_error(parser, &parser->current, "Expected column name");
            return 0;
        }
        char* col = ast_dup_token_text(parser->current.start, parser->current.length);
        if (!col || !add_select_column(q, col)) {
            set_error(parser, &parser->current, "Out of memory while storing selected columns");
            return 0;
        }
        advance(parser);
        if (!match(parser, TOK_COMMA)) {
            break;
        }
    }
    return 1;
}

void parser_init(Parser* parser, const char* input) {
    lexer_init(&parser->lexer, input);
    parser->has_error = 0;
    parser->error.line = 1;
    parser->error.col = 1;
    parser->error.message[0] = '\0';
    advance(parser);
}

Query* parse_query(Parser* parser) {
    Query* q = query_create();
    if (!q) {
        set_error(parser, &parser->current, "Out of memory" );
        return NULL;
    }

    if (!consume(parser, TOK_SELECT, "Expected SELECT")) {
        query_free(q);
        return NULL;
    }

    if (!parse_select_list(parser, q)) {
        query_free(q);
        return NULL;
    }

    if (!consume(parser, TOK_FROM, "Expected FROM after SELECT list")) {
        query_free(q);
        return NULL;
    }

    // Table name
    if (!check(parser, TOK_IDENT)) {
        set_error(parser, &parser->current, "Expected table name after FROM");
        query_free(q);
        return NULL;
    }
    q->table = ast_dup_token_text(parser->current.start, parser->current.length);
    if (!q->table) {
        set_error(parser, &parser->current, "Out of memory while storing table name");
        query_free(q);
        return NULL;
    }
    advance(parser);

    // Optional JOIN ... ON ...
    // Supported forms:
    //   - [INNER] JOIN ... ON ...
    //   - LEFT [OUTER] JOIN ... ON ...
    //   - RIGHT [OUTER] JOIN ... ON ...
    //   - JOIN ... ON ...   (treated as INNER JOIN)
    int saw_join_prefix = 0;
    JoinType join_type = JOIN_INNER;
    if (match(parser, TOK_INNER)) {
        saw_join_prefix = 1;
        join_type = JOIN_INNER;
    } else if (match(parser, TOK_LEFT)) {
        saw_join_prefix = 1;
        join_type = JOIN_LEFT;
    } else if (match(parser, TOK_RIGHT)) {
        saw_join_prefix = 1;
        join_type = JOIN_RIGHT;
    } else if (match(parser, TOK_FULL)) {
        saw_join_prefix = 1;
        join_type = JOIN_FULL;
    }

    // Optional OUTER keyword (only meaningful for LEFT/RIGHT; accepted for simplicity)
    if (saw_join_prefix && (join_type == JOIN_LEFT || join_type == JOIN_RIGHT || join_type == JOIN_FULL)) {
        (void)match(parser, TOK_OUTER);
    }

    if (match(parser, TOK_JOIN)) {
        Join* join = (Join*)calloc(1, sizeof(Join));
        if (!join) {
            set_error(parser, &parser->current, "Out of memory while building JOIN clause");
            query_free(q);
            return NULL;
        }

        join->type = join_type;

        if (!check(parser, TOK_IDENT)) {
            set_error(parser, &parser->current, "Expected table name after JOIN");
            free(join);
            query_free(q);
            return NULL;
        }
        join->table = ast_dup_token_text(parser->current.start, parser->current.length);
        if (!join->table) {
            set_error(parser, &parser->current, "Out of memory while storing JOIN table name");
            free(join);
            query_free(q);
            return NULL;
        }
        advance(parser);

        if (!consume(parser, TOK_ON, "Expected ON after JOIN table")) {
            free(join->table);
            free(join);
            query_free(q);
            return NULL;
        }

        if (!check(parser, TOK_IDENT)) {
            set_error(parser, &parser->current, "Expected column reference after ON");
            free(join->table);
            free(join);
            query_free(q);
            return NULL;
        }
        join->left_ref = ast_dup_token_text(parser->current.start, parser->current.length);
        if (!join->left_ref) {
            set_error(parser, &parser->current, "Out of memory while storing join left column");
            free(join->table);
            free(join);
            query_free(q);
            return NULL;
        }
        advance(parser);

        if (!consume(parser, TOK_OP_EQ, "Expected '=' in JOIN ON condition")) {
            free(join->left_ref);
            free(join->table);
            free(join);
            query_free(q);
            return NULL;
        }

        if (!check(parser, TOK_IDENT)) {
            set_error(parser, &parser->current, "Expected column reference after '=' in JOIN ON condition");
            free(join->left_ref);
            free(join->table);
            free(join);
            query_free(q);
            return NULL;
        }
        join->right_ref = ast_dup_token_text(parser->current.start, parser->current.length);
        if (!join->right_ref) {
            set_error(parser, &parser->current, "Out of memory while storing join right column");
            free(join->left_ref);
            free(join->table);
            free(join);
            query_free(q);
            return NULL;
        }
        advance(parser);

        q->join = join;
    } else if (saw_join_prefix) {
        set_error(parser, &parser->current, "Expected JOIN after join type keyword");
        query_free(q);
        return NULL;
    }

    // Optional WHERE
    if (match(parser, TOK_WHERE)) {
        if (!check(parser, TOK_IDENT)) {
            set_error(parser, &parser->current, "Expected column name after WHERE");
            query_free(q);
            return NULL;
        }

        Condition* cond = (Condition*)calloc(1, sizeof(Condition));
        if (!cond) {
            set_error(parser, &parser->current, "Out of memory while building WHERE condition");
            query_free(q);
            return NULL;
        }

        cond->column = ast_dup_token_text(parser->current.start, parser->current.length);
        if (!cond->column) {
            free(cond);
            set_error(parser, &parser->current, "Out of memory while storing WHERE column");
            query_free(q);
            return NULL;
        }
        advance(parser);

        cond->op = parse_op(parser);
        if (parser->has_error) {
            free(cond->column);
            free(cond);
            query_free(q);
            return NULL;
        }

        if (check(parser, TOK_STRING)) {
            // Strip surrounding quotes
            const char* s = parser->current.start;
            size_t n = parser->current.length;
            if (n < 2) {
                set_error(parser, &parser->current, "Invalid string literal");
                free(cond->column);
                free(cond);
                query_free(q);
                return NULL;
            }
            cond->literal.type = LIT_STRING;
            cond->literal.string_value = ast_dup_token_text(s + 1, n - 2);
            if (!cond->literal.string_value) {
                set_error(parser, &parser->current, "Out of memory while storing string literal");
                free(cond->column);
                free(cond);
                query_free(q);
                return NULL;
            }
            advance(parser);
        } else if (check(parser, TOK_NUMBER)) {
            char buf[64];
            size_t copy = parser->current.length;
            if (copy >= sizeof(buf)) copy = sizeof(buf) - 1;
            memcpy(buf, parser->current.start, copy);
            buf[copy] = '\0';
            cond->literal.type = LIT_NUMBER;
            cond->literal.number_value = strtod(buf, NULL);
            advance(parser);
        } else {
            set_error(parser, &parser->current, "Expected string or number literal after comparison operator");
            free(cond->column);
            free(cond);
            query_free(q);
            return NULL;
        }

        q->where = cond;
    }

    // Optional ';'
    match(parser, TOK_SEMICOLON);

    if (!consume(parser, TOK_EOF, "Unexpected tokens after end of query")) {
        query_free(q);
        return NULL;
    }

    return q;
}
