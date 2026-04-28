#pragma once

#include "ast.h"

typedef struct ExecError {
    char message[256];
} ExecError;

int execute_query(const Query* query, ExecError* error);
