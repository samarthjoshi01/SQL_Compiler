#include "csv.h"

#include <ctype.h>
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

static void rstrip_newline(char* s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[n - 1] = '\0';
        n--;
    }
}

static int push_field(char*** fields, size_t* count, char* value) {
    char** next = (char**)realloc(*fields, (*count + 1) * sizeof(char*));
    if (!next) {
        free(value);
        return 0;
    }
    *fields = next;
    (*fields)[(*count)++] = value;
    return 1;
}

static int parse_csv_line(const char* line, char*** out_fields, size_t* out_count) {
    *out_fields = NULL;
    *out_count = 0;

    const char* p = line;
    while (*p) {
        // Field parsing (supports quoted fields)
        if (*p == '"') {
            p++; // skip opening quote
            const char* start = p;
            char* buf = NULL;
            size_t cap = 64;
            size_t len = 0;
            buf = (char*)malloc(cap);
            if (!buf) return 0;

            while (*p) {
                if (*p == '"' && p[1] == '"') {
                    // escaped quote
                    if (len + 1 >= cap) {
                        cap *= 2;
                        char* nb = (char*)realloc(buf, cap);
                        if (!nb) { free(buf); return 0; }
                        buf = nb;
                    }
                    buf[len++] = '"';
                    p += 2;
                    continue;
                }
                if (*p == '"') {
                    break;
                }
                if (len + 1 >= cap) {
                    cap *= 2;
                    char* nb = (char*)realloc(buf, cap);
                    if (!nb) { free(buf); return 0; }
                    buf = nb;
                }
                buf[len++] = *p;
                p++;
            }
            (void)start;
            if (*p != '"') { free(buf); return 0; }
            p++; // closing quote
            buf[len] = '\0';
            if (!push_field(out_fields, out_count, buf)) return 0;
            if (*p == ',') p++;
            continue;
        }

        const char* start = p;
        while (*p && *p != ',') p++;
        size_t n = (size_t)(p - start);
        // Trim spaces around unquoted field
        while (n > 0 && isspace((unsigned char)start[0])) { start++; n--; }
        while (n > 0 && isspace((unsigned char)start[n - 1])) { n--; }
        char* v = str_dup_n(start, n);
        if (!v) return 0;
        if (!push_field(out_fields, out_count, v)) return 0;
        if (*p == ',') p++;
    }

    return 1;
}

void* csv_fopen(const char* path) {
    return (void*)fopen(path, "rb");
}

void csv_fclose(void* file_handle) {
    if (!file_handle) return;
    fclose((FILE*)file_handle);
}

int csv_open_and_read_header(const char* path, CsvTable* table, char* err, size_t err_len) {
    memset(table, 0, sizeof(*table));
    FILE* f = (FILE*)csv_fopen(path);
    if (!f) {
        snprintf(err, err_len, "Failed to open CSV: %s", path);
        return 0;
    }

    char line[8192];
    if (!fgets(line, (int)sizeof(line), f)) {
        csv_fclose(f);
        snprintf(err, err_len, "CSV is empty: %s", path);
        return 0;
    }
    rstrip_newline(line);

    if (!parse_csv_line(line, &table->headers, &table->header_count)) {
        csv_fclose(f);
        snprintf(err, err_len, "Failed to parse CSV header: %s", path);
        return 0;
    }

    // Keep file open for subsequent reads by returning it via a hidden global is messy.
    // Instead, callers that need rows should open the file themselves.
    csv_fclose(f);
    return 1;
}

void csv_free_table(CsvTable* table) {
    for (size_t i = 0; i < table->header_count; i++) {
        free(table->headers[i]);
    }
    free(table->headers);
    table->headers = NULL;
    table->header_count = 0;
}

static int read_line_dynamic(FILE* f, char** out_line) {
    *out_line = NULL;
    size_t cap = 1024;
    size_t len = 0;
    char* buf = (char*)malloc(cap);
    if (!buf) return 0;

    int c;
    while ((c = fgetc(f)) != EOF) {
        if (len + 1 >= cap) {
            cap *= 2;
            char* nb = (char*)realloc(buf, cap);
            if (!nb) { free(buf); return 0; }
            buf = nb;
        }
        buf[len++] = (char)c;
        if (c == '\n') break;
    }
    if (len == 0 && c == EOF) {
        free(buf);
        return 0;
    }
    buf[len] = '\0';
    *out_line = buf;
    return 1;
}

int csv_read_row(void* file_handle, CsvRow* row, char* err, size_t err_len) {
    memset(row, 0, sizeof(*row));
    FILE* f = (FILE*)file_handle;
    char* line = NULL;
    if (!read_line_dynamic(f, &line)) {
        return 0; // EOF
    }
    rstrip_newline(line);
    if (!parse_csv_line(line, &row->fields, &row->count)) {
        snprintf(err, err_len, "Failed to parse CSV row");
        free(line);
        return -1;
    }
    free(line);
    return 1;
}

void csv_free_row(CsvRow* row) {
    for (size_t i = 0; i < row->count; i++) {
        free(row->fields[i]);
    }
    free(row->fields);
    row->fields = NULL;
    row->count = 0;
}
