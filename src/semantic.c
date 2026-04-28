#include "semantic.h"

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
        snprintf(err, err_len, "Ambiguous column reference '%s' (exists in both tables). Qualify as '%s.%s' or '%s.%s'", ref, table1_name, ref, table2_name, ref);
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

int semantic_validate(const Query* query, SemanticError* error) {
    if (!query || !query->table) {
        snprintf(error->message, sizeof(error->message), "Missing table name");
        return 0;
    }

    char t1p1[512];
    char t1p2[512];
    build_table_path(query->table, t1p1, sizeof(t1p1));
    snprintf(t1p2, sizeof(t1p2), "data/%s", t1p1);

    const char* t1_chosen = NULL;
    if (file_exists(t1p1)) t1_chosen = t1p1;
    else if (file_exists(t1p2)) t1_chosen = t1p2;
    if (!t1_chosen) {
        snprintf(error->message, sizeof(error->message), "CSV file not found: '%s' (or '%s')", t1p1, t1p2);
        return 0;
    }

    CsvTable t1 = {0};
    char csv_err[256];
    if (!csv_open_and_read_header(t1_chosen, &t1, csv_err, sizeof(csv_err))) {
        snprintf(error->message, sizeof(error->message), "%s", csv_err);
        return 0;
    }

    CsvTable t2 = {0};
    const char* t2_chosen = NULL;
    if (query->join) {
        char t2p1[512];
        char t2p2[512];
        build_table_path(query->join->table, t2p1, sizeof(t2p1));
        snprintf(t2p2, sizeof(t2p2), "data/%s", t2p1);
        if (file_exists(t2p1)) t2_chosen = t2p1;
        else if (file_exists(t2p2)) t2_chosen = t2p2;
        if (!t2_chosen) {
            snprintf(error->message, sizeof(error->message), "CSV file not found for JOIN: '%s' (or '%s')", t2p1, t2p2);
            csv_free_table(&t1);
            return 0;
        }
        if (!csv_open_and_read_header(t2_chosen, &t2, csv_err, sizeof(csv_err))) {
            snprintf(error->message, sizeof(error->message), "%s", csv_err);
            csv_free_table(&t1);
            return 0;
        }
    }

    int ok = 1;

    // Validate JOIN ON refs
    if (ok && query->join) {
        RefTable wl, wr;
        int il, ir;
        if (!resolve_column_ref(query->join->left_ref, query->table, &t1, query->join->table, &t2, &wl, &il, csv_err, sizeof(csv_err))) {
            snprintf(error->message, sizeof(error->message), "JOIN ON: %s", csv_err);
            ok = 0;
        }
        if (ok && !resolve_column_ref(query->join->right_ref, query->table, &t1, query->join->table, &t2, &wr, &ir, csv_err, sizeof(csv_err))) {
            snprintf(error->message, sizeof(error->message), "JOIN ON: %s", csv_err);
            ok = 0;
        }
        if (ok && wl == wr) {
            snprintf(error->message, sizeof(error->message), "JOIN ON must reference one column from each table");
            ok = 0;
        }
    }

    // Validate SELECT columns
    if (ok && !query->select_all) {
        for (size_t i = 0; i < query->select_count; i++) {
            RefTable w;
            int idx;
            if (!resolve_column_ref(query->select_columns[i], query->table, &t1, query->join ? query->join->table : NULL, query->join ? &t2 : NULL, &w, &idx, csv_err, sizeof(csv_err))) {
                snprintf(error->message, sizeof(error->message), "SELECT: %s", csv_err);
                ok = 0;
                break;
            }
        }
    }

    // Validate WHERE column
    if (ok && query->where) {
        RefTable w;
        int idx;
        if (!resolve_column_ref(query->where->column, query->table, &t1, query->join ? query->join->table : NULL, query->join ? &t2 : NULL, &w, &idx, csv_err, sizeof(csv_err))) {
            snprintf(error->message, sizeof(error->message), "WHERE: %s", csv_err);
            ok = 0;
        }
    }

    csv_free_table(&t1);
    if (query->join) {
        csv_free_table(&t2);
    }
    return ok;
}
