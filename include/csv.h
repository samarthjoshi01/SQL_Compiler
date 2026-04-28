#pragma once

#include <stddef.h>

typedef struct CsvRow {
    char** fields;
    size_t count;
} CsvRow;

typedef struct CsvTable {
    char** headers;
    size_t header_count;
} CsvTable;

int csv_open_and_read_header(const char* path, CsvTable* table, char* err, size_t err_len);
void csv_free_table(CsvTable* table);

int csv_read_row(void* file_handle, CsvRow* row, char* err, size_t err_len);
void csv_free_row(CsvRow* row);

void* csv_fopen(const char* path);
void csv_fclose(void* file_handle);
