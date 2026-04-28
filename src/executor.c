#include "executor.h"

#include "csv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int file_exists(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int ends_with_csv(const char* s) {
    size_t n = strlen(s);
    if (n < 4) return 0;
    return (s[n - 4] == '.') && (s[n - 3] == 'c' || s[n - 3] == 'C') && (s[n - 2] == 's' || s[n - 2] == 'S') && (s[n - 1] == 'v' || s[n - 1] == 'V');
}

static void build_table_path(const char* table, char* out, size_t out_len) {
    if (ends_with_csv(table)) {
        snprintf(out, out_len, "%s", table);
    } else {
        snprintf(out, out_len, "%s.csv", table);
    }
}

static int header_index(const CsvTable* table, const char* name) {
    for (size_t i = 0; i < table->header_count; i++) {
        if (strcmp(table->headers[i], name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

typedef enum RefTable {
    REF_TABLE1 = 1,
    REF_TABLE2 = 2
} RefTable;

static int split_qualified(const char* ref, char* out_table, size_t out_table_len, char* out_col, size_t out_col_len) {
    const char* dot = strchr(ref, '.');
    if (!dot) return 0;
    size_t tn = (size_t)(dot - ref);
    size_t cn = strlen(dot + 1);
    if (tn == 0 || cn == 0) return 0;
    if (tn + 1 > out_table_len || cn + 1 > out_col_len) return 0;
    memcpy(out_table, ref, tn);
    out_table[tn] = '\0';
    memcpy(out_col, dot + 1, cn);
    out_col[cn] = '\0';
    return 1;
}

static int resolve_column_ref(
    const char* ref,
    const char* table1_name,
    const CsvTable* table1,
    const char* table2_name,
    const CsvTable* table2,
    RefTable* which,
    int* index,
    char* err,
    size_t err_len
) {
    char qt[128];
    char qc[128];
    if (split_qualified(ref, qt, sizeof(qt), qc, sizeof(qc))) {
        if (strcmp(qt, table1_name) == 0) {
            int idx = header_index(table1, qc);
            if (idx < 0) {
                snprintf(err, err_len, "Unknown column '%s' on table '%s'", qc, table1_name);
                return 0;
            }
            *which = REF_TABLE1;
            *index = idx;
            return 1;
        }
        if (table2 && strcmp(qt, table2_name) == 0) {
            int idx = header_index(table2, qc);
            if (idx < 0) {
                snprintf(err, err_len, "Unknown column '%s' on table '%s'", qc, table2_name);
                return 0;
            }
            *which = REF_TABLE2;
            *index = idx;
            return 1;
        }
        snprintf(err, err_len, "Unknown table qualifier '%s' in column reference '%s'", qt, ref);
        return 0;
    }

    int idx1 = header_index(table1, ref);
    int idx2 = table2 ? header_index(table2, ref) : -1;

    if (idx1 >= 0 && idx2 >= 0) {
        snprintf(err, err_len, "Ambiguous column reference '%s'", ref);
        return 0;
    }
    if (idx1 >= 0) {
        *which = REF_TABLE1;
        *index = idx1;
        return 1;
    }
    if (idx2 >= 0) {
        *which = REF_TABLE2;
        *index = idx2;
        return 1;
    }

    snprintf(err, err_len, "Unknown column '%s'", ref);
    return 0;
}

static int compare_strings(const char* a, const char* b, CompareOp op) {
    int cmp = strcmp(a, b);
    switch (op) {
        case OP_EQ: return cmp == 0;
        case OP_NE: return cmp != 0;
        case OP_LT: return cmp < 0;
        case OP_LE: return cmp <= 0;
        case OP_GT: return cmp > 0;
        case OP_GE: return cmp >= 0;
        default: return 0;
    }
}

static int compare_numbers(double a, double b, CompareOp op) {
    switch (op) {
        case OP_EQ: return a == b;
        case OP_NE: return a != b;
        case OP_LT: return a < b;
        case OP_LE: return a <= b;
        case OP_GT: return a > b;
        case OP_GE: return a >= b;
        default: return 0;
    }
}

static int row_matches(const CsvTable* table, const CsvRow* row, const Condition* cond) {
    if (!cond) return 1;
    int idx = header_index(table, cond->column);
    if (idx < 0) return 0;
    if ((size_t)idx >= row->count) return 0;
    const char* field = row->fields[idx];

    if (cond->literal.type == LIT_NUMBER) {
        char* endp = NULL;
        double v = strtod(field, &endp);
        if (endp == field) {
            // Not a number, treat as non-match
            return 0;
        }
        return compare_numbers(v, cond->literal.number_value, cond->op);
    }

    return compare_strings(field, cond->literal.string_value ? cond->literal.string_value : "", cond->op);
}

static int row_matches_joined(
    const CsvTable* t1,
    const CsvRow* r1,
    const char* t1_name,
    const CsvTable* t2,
    const CsvRow* r2,
    const char* t2_name,
    const Condition* cond
) {
    if (!cond) return 1;

    char err[128];
    RefTable which;
    int idx;
    if (!resolve_column_ref(cond->column, t1_name, t1, t2_name, t2, &which, &idx, err, sizeof(err))) {
        return 0;
    }

    const char* field = NULL;
    if (which == REF_TABLE1) {
        if (!r1) return 0;
        if ((size_t)idx >= r1->count) return 0;
        field = r1->fields[idx];
    } else {
        if (!r2) return 0;
        if ((size_t)idx >= r2->count) return 0;
        field = r2->fields[idx];
    }

    if (cond->literal.type == LIT_NUMBER) {
        char* endp = NULL;
        double v = strtod(field, &endp);
        if (endp == field) return 0;
        return compare_numbers(v, cond->literal.number_value, cond->op);
    }

    return compare_strings(field, cond->literal.string_value ? cond->literal.string_value : "", cond->op);
}

static void print_join_value(const CsvRow* row, int idx) {
    if (!row) return;
    if (idx < 0 || (size_t)idx >= row->count) return;
    printf("%s", row->fields[idx]);
}

typedef struct SelectItem {
    RefTable which;
    int idx;
    const char* header_name;
} SelectItem;

static int build_select_items_join(
    const Query* query,
    const CsvTable* t1,
    const char* t1_name,
    const CsvTable* t2,
    const char* t2_name,
    SelectItem** out_items,
    size_t* out_count,
    char* err,
    size_t err_len
) {
    *out_items = NULL;
    *out_count = 0;

    if (query->select_all) {
        size_t count = t1->header_count + t2->header_count;
        SelectItem* items = (SelectItem*)calloc(count, sizeof(SelectItem));
        if (!items) {
            snprintf(err, err_len, "Out of memory");
            return 0;
        }
        size_t k = 0;
        for (size_t i = 0; i < t1->header_count; i++) {
            items[k].which = REF_TABLE1;
            items[k].idx = (int)i;
            items[k].header_name = t1->headers[i];
            k++;
        }
        for (size_t i = 0; i < t2->header_count; i++) {
            items[k].which = REF_TABLE2;
            items[k].idx = (int)i;
            items[k].header_name = t2->headers[i];
            k++;
        }
        *out_items = items;
        *out_count = count;
        return 1;
    }

    SelectItem* items = (SelectItem*)calloc(query->select_count, sizeof(SelectItem));
    if (!items) {
        snprintf(err, err_len, "Out of memory");
        return 0;
    }

    for (size_t i = 0; i < query->select_count; i++) {
        RefTable which;
        int idx;
        if (!resolve_column_ref(query->select_columns[i], t1_name, t1, t2_name, t2, &which, &idx, err, err_len)) {
            free(items);
            return 0;
        }
        items[i].which = which;
        items[i].idx = idx;
        items[i].header_name = (which == REF_TABLE1) ? t1->headers[idx] : t2->headers[idx];
    }
    *out_items = items;
    *out_count = query->select_count;
    return 1;
}

int execute_query(const Query* query, ExecError* error) {
    if (!query || !query->table) {
        snprintf(error->message, sizeof(error->message), "Missing table name");
        return 0;
    }

    char path1[512];
    char path2[512];
    build_table_path(query->table, path1, sizeof(path1));
    snprintf(path2, sizeof(path2), "data/%s", path1);

    const char* chosen = NULL;
    if (file_exists(path1)) chosen = path1;
    else if (file_exists(path2)) chosen = path2;

    if (!chosen) {
        snprintf(error->message, sizeof(error->message), "CSV file not found");
        return 0;
    }

    // Read header for first table
    CsvTable table = {0};
    char csv_err[256];
    if (!csv_open_and_read_header(chosen, &table, csv_err, sizeof(csv_err))) {
        snprintf(error->message, sizeof(error->message), "%s", csv_err);
        return 0;
    }

    // JOIN path
    if (query->join) {
        char j1[512];
        char j2[512];
        build_table_path(query->join->table, j1, sizeof(j1));
        snprintf(j2, sizeof(j2), "data/%s", j1);
        const char* chosen2 = NULL;
        if (file_exists(j1)) chosen2 = j1;
        else if (file_exists(j2)) chosen2 = j2;

        if (!chosen2) {
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "CSV file not found for JOIN");
            return 0;
        }

        CsvTable table2 = {0};
        if (!csv_open_and_read_header(chosen2, &table2, csv_err, sizeof(csv_err))) {
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "%s", csv_err);
            return 0;
        }

        // Resolve join columns
        RefTable wl, wr;
        int il, ir;
        if (!resolve_column_ref(query->join->left_ref, query->table, &table, query->join->table, &table2, &wl, &il, csv_err, sizeof(csv_err)) ||
            !resolve_column_ref(query->join->right_ref, query->table, &table, query->join->table, &table2, &wr, &ir, csv_err, sizeof(csv_err))) {
            csv_free_table(&table2);
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "JOIN ON: %s", csv_err);
            return 0;
        }
        if (wl == wr) {
            csv_free_table(&table2);
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "JOIN ON must reference one column from each table");
            return 0;
        }
        int t1_join_idx = (wl == REF_TABLE1) ? il : ir;
        int t2_join_idx = (wl == REF_TABLE1) ? ir : il;

        // Build select items
        SelectItem* items = NULL;
        size_t item_count = 0;
        if (!build_select_items_join(query, &table, query->table, &table2, query->join->table, &items, &item_count, csv_err, sizeof(csv_err))) {
            csv_free_table(&table2);
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "%s", csv_err);
            return 0;
        }

        // Print header
        for (size_t i = 0; i < item_count; i++) {
            if (i) printf(",");
            if (query->select_all) {
                const char* prefix = (items[i].which == REF_TABLE1) ? query->table : query->join->table;
                printf("%s.%s", prefix, items[i].header_name);
            } else {
                printf("%s", items[i].header_name);
            }
        }
        printf("\n");

        // Load all rows from table2 into memory
        void* fh2 = csv_fopen(chosen2);
        if (!fh2) {
            free(items);
            csv_free_table(&table2);
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "Failed to open JOIN table for reading");
            return 0;
        }
        CsvRow skip2 = {0};
        int s2 = csv_read_row(fh2, &skip2, csv_err, sizeof(csv_err));
        if (s2 == -1) {
            csv_fclose(fh2);
            free(items);
            csv_free_table(&table2);
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "%s", csv_err);
            return 0;
        }
        csv_free_row(&skip2);

        CsvRow* rows2 = NULL;
        size_t rows2_count = 0;
        size_t rows2_cap = 0;
        for (;;) {
            CsvRow row = {0};
            int rr = csv_read_row(fh2, &row, csv_err, sizeof(csv_err));
            if (rr == 0) break;
            if (rr == -1) {
                for (size_t i = 0; i < rows2_count; i++) csv_free_row(&rows2[i]);
                free(rows2);
                csv_fclose(fh2);
                free(items);
                csv_free_table(&table2);
                csv_free_table(&table);
                snprintf(error->message, sizeof(error->message), "%s", csv_err);
                return 0;
            }
            if (rows2_count == rows2_cap) {
                size_t next_cap = rows2_cap ? rows2_cap * 2 : 64;
                CsvRow* next = (CsvRow*)realloc(rows2, next_cap * sizeof(CsvRow));
                if (!next) {
                    csv_free_row(&row);
                    for (size_t i = 0; i < rows2_count; i++) csv_free_row(&rows2[i]);
                    free(rows2);
                    csv_fclose(fh2);
                    free(items);
                    csv_free_table(&table2);
                    csv_free_table(&table);
                    snprintf(error->message, sizeof(error->message), "Out of memory");
                    return 0;
                }
                rows2 = next;
                rows2_cap = next_cap;
            }
            rows2[rows2_count++] = row;
        }
        csv_fclose(fh2);

        int* matched2 = NULL;
        if (query->join->type == JOIN_RIGHT || query->join->type == JOIN_FULL) {
            matched2 = (int*)calloc(rows2_count, sizeof(int));
            if (!matched2) {
                for (size_t i = 0; i < rows2_count; i++) csv_free_row(&rows2[i]);
                free(rows2);
                free(items);
                csv_free_table(&table2);
                csv_free_table(&table);
                snprintf(error->message, sizeof(error->message), "Out of memory");
                return 0;
            }
        }

        // Iterate table1 rows and join
        void* fh1 = csv_fopen(chosen);
        if (!fh1) {
            for (size_t i = 0; i < rows2_count; i++) csv_free_row(&rows2[i]);
            free(rows2);
            free(items);
            csv_free_table(&table2);
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "Failed to open primary table for reading");
            return 0;
        }
        CsvRow skip1 = {0};
        int s1 = csv_read_row(fh1, &skip1, csv_err, sizeof(csv_err));
        if (s1 == -1) {
            csv_fclose(fh1);
            for (size_t i = 0; i < rows2_count; i++) csv_free_row(&rows2[i]);
            free(rows2);
            free(items);
            csv_free_table(&table2);
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "%s", csv_err);
            return 0;
        }
        csv_free_row(&skip1);

        for (;;) {
            CsvRow r1 = {0};
            int rr = csv_read_row(fh1, &r1, csv_err, sizeof(csv_err));
            if (rr == 0) break;
            if (rr == -1) {
                csv_fclose(fh1);
                csv_free_row(&r1);
                for (size_t i = 0; i < rows2_count; i++) csv_free_row(&rows2[i]);
                free(rows2);
                free(matched2);
                free(items);
                csv_free_table(&table2);
                csv_free_table(&table);
                snprintf(error->message, sizeof(error->message), "%s", csv_err);
                return 0;
            }

            int any_join_match = 0;
            if ((size_t)t1_join_idx < r1.count) {
                const char* key1 = r1.fields[t1_join_idx];
                for (size_t j = 0; j < rows2_count; j++) {
                    CsvRow* r2 = &rows2[j];
                    if ((size_t)t2_join_idx >= r2->count) continue;
                    const char* key2 = r2->fields[t2_join_idx];
                    if (strcmp(key1, key2) != 0) continue;

                    any_join_match = 1;
                    if (matched2) matched2[j] = 1; // mark match regardless of WHERE

                    if (!row_matches_joined(&table, &r1, query->table, &table2, r2, query->join->table, query->where)) {
                        continue;
                    }

                    for (size_t i = 0; i < item_count; i++) {
                        if (i) printf(",");
                        if (items[i].which == REF_TABLE1) {
                            print_join_value(&r1, items[i].idx);
                        } else {
                            print_join_value(r2, items[i].idx);
                        }
                    }
                    printf("\n");
                }
            }

            // LEFT/FULL JOIN: emit unmatched left rows (null-extended right side)
            if ((query->join->type == JOIN_LEFT || query->join->type == JOIN_FULL) && !any_join_match) {
                if (row_matches_joined(&table, &r1, query->table, &table2, NULL, query->join->table, query->where)) {
                    for (size_t i = 0; i < item_count; i++) {
                        if (i) printf(",");
                        if (items[i].which == REF_TABLE1) {
                            print_join_value(&r1, items[i].idx);
                        } else {
                            // blank for missing right side
                        }
                    }
                    printf("\n");
                }
            }

            csv_free_row(&r1);
        }

        // RIGHT/FULL JOIN: emit unmatched right rows (null-extended left side)
        if (query->join->type == JOIN_RIGHT || query->join->type == JOIN_FULL) {
            for (size_t j = 0; j < rows2_count; j++) {
                if (matched2 && matched2[j]) continue;
                CsvRow* r2 = &rows2[j];
                if (row_matches_joined(&table, NULL, query->table, &table2, r2, query->join->table, query->where)) {
                    for (size_t i = 0; i < item_count; i++) {
                        if (i) printf(",");
                        if (items[i].which == REF_TABLE1) {
                            // blank for missing left side
                        } else {
                            print_join_value(r2, items[i].idx);
                        }
                    }
                    printf("\n");
                }
            }
        }

        csv_fclose(fh1);
        for (size_t i = 0; i < rows2_count; i++) csv_free_row(&rows2[i]);
        free(rows2);
        free(matched2);
        free(items);
        csv_free_table(&table2);
        csv_free_table(&table);
        return 1;
    }

    // Determine selected column indices
    int* select_idx = NULL;
    size_t select_count = 0;
    if (query->select_all) {
        select_count = table.header_count;
        select_idx = (int*)malloc(select_count * sizeof(int));
        if (!select_idx) {
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "Out of memory");
            return 0;
        }
        for (size_t i = 0; i < select_count; i++) {
            select_idx[i] = (int)i;
        }
    } else {
        select_count = query->select_count;
        select_idx = (int*)malloc(select_count * sizeof(int));
        if (!select_idx) {
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "Out of memory");
            return 0;
        }
        for (size_t i = 0; i < select_count; i++) {
            int idx = header_index(&table, query->select_columns[i]);
            select_idx[i] = idx;
        }
    }

    // Print header
    for (size_t i = 0; i < select_count; i++) {
        if (i) printf(",");
        printf("%s", table.headers[select_idx[i]]);
    }
    printf("\n");

    // Open file and iterate rows (skip header)
    void* fh = csv_fopen(chosen);
    if (!fh) {
        free(select_idx);
        csv_free_table(&table);
        snprintf(error->message, sizeof(error->message), "Failed to open CSV for row reading");
        return 0;
    }
    // Skip header line
    CsvRow dummy = {0};
    int r = csv_read_row(fh, &dummy, csv_err, sizeof(csv_err));
    if (r == -1) {
        csv_fclose(fh);
        free(select_idx);
        csv_free_table(&table);
        snprintf(error->message, sizeof(error->message), "%s", csv_err);
        return 0;
    }
    csv_free_row(&dummy);

    for (;;) {
        CsvRow row = {0};
        int rr = csv_read_row(fh, &row, csv_err, sizeof(csv_err));
        if (rr == 0) break; // EOF
        if (rr == -1) {
            csv_fclose(fh);
            free(select_idx);
            csv_free_table(&table);
            snprintf(error->message, sizeof(error->message), "%s", csv_err);
            return 0;
        }

        if (row_matches(&table, &row, query->where)) {
            for (size_t i = 0; i < select_count; i++) {
                if (i) printf(",");
                int idx = select_idx[i];
                if (idx < 0 || (size_t)idx >= row.count) {
                    printf("");
                } else {
                    printf("%s", row.fields[idx]);
                }
            }
            printf("\n");
        }
        csv_free_row(&row);
    }

    csv_fclose(fh);
    free(select_idx);
    csv_free_table(&table);
    return 1;
}
