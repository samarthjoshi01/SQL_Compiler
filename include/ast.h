#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum CompareOp {
    OP_EQ,
    OP_NE,
    OP_LT,
    OP_LE,
    OP_GT,
    OP_GE
} CompareOp;

typedef enum LiteralType {
    LIT_STRING,
    LIT_NUMBER
} LiteralType;

typedef struct Literal {
    LiteralType type;
    char* string_value;
    double number_value;
} Literal;

typedef struct Condition {
    char* column;
    CompareOp op;
    Literal literal;
} Condition;

typedef enum JoinType {
    JOIN_INNER,
    JOIN_LEFT,
    JOIN_RIGHT,
    JOIN_FULL
} JoinType;

typedef struct Join {
    JoinType type;
    char* table;
    char* left_ref;
    char* right_ref;
} Join;

typedef struct Query {
    bool select_all;
    char** select_columns;
    size_t select_count;

    char* table;
    Join* join;
    Condition* where;
} Query;

Query* query_create(void);
void query_free(Query* query);

void query_print_tree(const Query* query);
