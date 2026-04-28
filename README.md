# SQL Compiler (CSV-backed)

Implements a small SQL-like compiler pipeline (lexing → parsing → semantic checks → execution) that runs `SELECT ... FROM ... [WHERE ...]` queries against CSV files.

This project is structured to match the workflow described in `Compiler_report2.pdf`:
- lexical analysis (tokenization)
- syntax analysis (recursive descent parser + parse tree)
- semantic analysis (CSV file + column validation)
- execution (filter rows by `WHERE`, print selected columns)

## Supported SQL subset

Grammar (case-insensitive keywords):

```
query        := SELECT select_list FROM table [inner_join] [WHERE condition] [';'] EOF
select_list  := '*' | ident (',' ident)*
inner_join   := ([INNER] JOIN | LEFT [OUTER] JOIN | RIGHT [OUTER] JOIN | FULL [OUTER] JOIN) table ON ident '=' ident
condition    := ident op literal
op           := '=' | '!=' | '<' | '<=' | '>' | '>='
literal      := number | string
string       := '...'
table        := ident_or_path
```

Notes:
- `table` is treated as a CSV filename (e.g. `students.csv`). If no extension is provided, `.csv` is appended.
- CSV lookup order: (1) exact path as provided, (2) `data/<table>`.
- With JOIN, column references in SELECT/ON/WHERE may be qualified like `students.id`. Unqualified names must be unambiguous.

## Build (Windows / MinGW)

Prereqs:
- `gcc` (MinGW)

Build:

```
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

The binary will be at `build/sqlc.exe`.

## Run

```
build/sqlc.exe examples/query_select_where.sql
```

## Frontend (Web UI)

A minimal local web UI is provided to run queries without the terminal.

Prereqs:
- Python 3.10+ (a virtualenv is recommended)

Install:

```
pip install -r frontend/requirements.txt
```

Run:

```
powershell -ExecutionPolicy Bypass -File .\run_frontend.ps1
```

Then open `http://127.0.0.1:5000/`.

Notes:
- If `build/sqlc.exe` is missing, the frontend will attempt to build it using `build.ps1`.
- To use an uploaded CSV in queries, give it a table name (like `students2`) and query it via `FROM students2`.

## Examples

- Data: `data/students.csv`
- Queries: `examples/*.sql`

## Optional: Lex/Flex spec

The lexer rules live in `src/lexer.l` (Flex format).

- If `flex` is available, `build.ps1` will generate `build/lexer_flex.c` and compile it.
- If `flex` is not available, the build falls back to the hand-written lexer in `src/lexer_manual.c`.

On Windows you can install Flex via winget:

```
winget install --id GnuWin32.Flex
```

Note: The older reference file `sql_lexer.l` is kept for comparison/history.

