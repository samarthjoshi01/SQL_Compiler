#pragma once

#include "ast.h"

typedef struct SemanticError {
    char message[256];
} SemanticError;

int semantic_validate(const Query* query, SemanticError* error);
