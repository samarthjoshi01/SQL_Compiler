#include "ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* str_dup_n(const char* s, size_t n) {
    char* out = (char*)malloc(n + 1);
    if (!out) return NULL;
    memcpy(out, s, n);
    out[n] = '\0';
    return out;
}

Query* query_create(void) {
    Query* q = (Query*)calloc(1, sizeof(Query));
    return q;
}

static void literal_free(Literal* lit) {
    if (lit->type == LIT_STRING) {
        free(lit->string_value);
        lit->string_value = NULL;
    }
}

void query_free(Query* query) {
    if (!query) return;
    for (size_t i = 0; i < query->select_count; i++) {
        free(query->select_columns[i]);
    }
    free(query->select_columns);
    free(query->table);
    if (query->join) {
        free(query->join->table);
        free(query->join->left_ref);
        free(query->join->right_ref);
        free(query->join);
    }
    if (query->where) {
        free(query->where->column);
        literal_free(&query->where->literal);
        free(query->where);
    }
    free(query);
}

static const char* op_name(CompareOp op) {
    switch (op) {
        case OP_EQ: return "=";
        case OP_NE: return "!=";
        case OP_LT: return "<";
        case OP_LE: return "<=";
        case OP_GT: return ">";
        case OP_GE: return ">=";
        default: return "?";
    }
}

static void indent(int n) {
    for (int i = 0; i < n; i++) {
        putchar(' ');
    }
}

void query_print_tree(const Query* query) {
    if (!query) {
        printf("(null query)\n");
        return;
    }

    printf("Query\n");
    indent(2);
    printf("SELECT\n");
    if (query->select_all) {
        indent(4);
        printf("*\n");
    } else {
        for (size_t i = 0; i < query->select_count; i++) {
            indent(4);
            printf("%s\n", query->select_columns[i]);
        }
    }
    indent(2);
    printf("FROM\n");
    indent(4);
    printf("%s\n", query->table ? query->table : "(missing)");

    if (query->join) {
        indent(2);
        switch (query->join->type) {
            case JOIN_LEFT: printf("LEFT JOIN\n"); break;
            case JOIN_RIGHT: printf("RIGHT JOIN\n"); break;
            case JOIN_FULL: printf("FULL JOIN\n"); break;
            case JOIN_INNER:
            default: printf("INNER JOIN\n"); break;
        }
        indent(4);
        printf("%s\n", query->join->table ? query->join->table : "(missing)");
        indent(2);
        printf("ON\n");
        indent(4);
        printf("%s = %s\n", query->join->left_ref ? query->join->left_ref : "(missing)",
               query->join->right_ref ? query->join->right_ref : "(missing)");
    }
    if (query->where) {
        indent(2);
        printf("WHERE\n");
        indent(4);
        printf("%s %s ", query->where->column, op_name(query->where->op));
        if (query->where->literal.type == LIT_STRING) {
            printf("'%s'\n", query->where->literal.string_value);
        } else {
            printf("%g\n", query->where->literal.number_value);
        }
    }
}

// Helpers used by parser
char* ast_dup_token_text(const char* start, size_t length) {
    return str_dup_n(start, length);
}
