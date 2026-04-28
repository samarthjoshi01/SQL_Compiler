#include "executor.h"
#include "parser.h"
#include "semantic.h"

#include <stdio.h>
#include <stdlib.h>

static char* read_entire_file(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0) { fclose(f); return NULL; }
    rewind(f);
    char* buf = (char*)malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t r = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[r] = '\0';
    return buf;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <query.sql>\n", argv[0]);
        return 2;
    }

    char* sql = read_entire_file(argv[1]);
    if (!sql) {
        fprintf(stderr, "Failed to read query file: %s\n", argv[1]);
        return 2;
    }

    Parser parser;
    parser_init(&parser, sql);
    Query* q = parse_query(&parser);
    if (!q) {
        fprintf(stderr, "Syntax error at %d:%d: %s\n", parser.error.line, parser.error.col, parser.error.message);
        lexer_destroy(&parser.lexer);
        free(sql);
        return 1;
    }

    printf("--- Parse Tree ---\n");
    query_print_tree(q);
    printf("\n--- Result ---\n");

    SemanticError sem_err;
    if (!semantic_validate(q, &sem_err)) {
        fprintf(stderr, "Semantic error: %s\n", sem_err.message);
        query_free(q);
        lexer_destroy(&parser.lexer);
        free(sql);
        return 1;
    }

    ExecError exec_err;
    if (!execute_query(q, &exec_err)) {
        fprintf(stderr, "Execution error: %s\n", exec_err.message);
        query_free(q);
        lexer_destroy(&parser.lexer);
        free(sql);
        return 1;
    }

    query_free(q);
    lexer_destroy(&parser.lexer);
    free(sql);
    return 0;
}
