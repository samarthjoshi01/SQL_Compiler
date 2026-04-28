from __future__ import annotations

import re
import subprocess
from pathlib import Path

from flask import Flask, render_template, request


ROOT = Path(__file__).resolve().parent.parent
DATA_DIR = ROOT / "data"
BUILD_EXE = ROOT / "build" / "sqlc.exe"
UPLOADS_DIR = Path(__file__).resolve().parent / "uploads"


TABLE_NAME_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")


app = Flask(__name__, template_folder="templates")


def _ensure_backend_built() -> tuple[bool, str]:
    if BUILD_EXE.exists():
        return True, ""
    try:
        result = subprocess.run(
            [
                "powershell",
                "-ExecutionPolicy",
                "Bypass",
                "-File",
                str(ROOT / "build.ps1"),
            ],
            cwd=str(ROOT),
            capture_output=True,
            text=True,
        )
        if result.returncode != 0:
            return False, (result.stdout + "\n" + result.stderr).strip()
    except Exception as exc:  # noqa: BLE001
        return False, str(exc)
    return (BUILD_EXE.exists(), "")


def _save_uploaded_csv(table_name: str) -> tuple[bool, str]:
    file = request.files.get("csv")
    if not file or file.filename == "":
        return True, ""  # no upload is fine

    if not TABLE_NAME_RE.match(table_name):
        return False, "Invalid table name. Use letters/digits/underscore, starting with a letter or underscore."

    DATA_DIR.mkdir(parents=True, exist_ok=True)
    dest = DATA_DIR / f"{table_name}.csv"
    file.save(dest)
    return True, f"Saved CSV as data/{table_name}.csv"


def _run_sqlc(sql_text: str) -> tuple[int, str, str]:
    tmp_dir = UPLOADS_DIR
    tmp_dir.mkdir(parents=True, exist_ok=True)
    query_path = tmp_dir / "query.sql"
    query_path.write_text(sql_text, encoding="utf-8")

    completed = subprocess.run(
        [str(BUILD_EXE), str(query_path)],
        cwd=str(ROOT),
        capture_output=True,
        text=True,
    )
    return completed.returncode, completed.stdout, completed.stderr


@app.get("/")
def index():
    return render_template(
        "index.html",
        sql="SELECT * FROM students;",
        table_name="",
        upload_message="",
        stdout="",
        stderr="",
        returncode=None,
    )


@app.post("/run")
def run_query():
    sql = (request.form.get("sql") or "").strip()
    table_name = (request.form.get("table_name") or "").strip()

    if not sql:
        return render_template(
            "index.html",
            sql=sql,
            table_name=table_name,
            upload_message="",
            stdout="",
            stderr="Query is empty",
            returncode=1,
        )

    ok, build_msg = _ensure_backend_built()
    if not ok:
        return render_template(
            "index.html",
            sql=sql,
            table_name=table_name,
            upload_message="",
            stdout="",
            stderr=f"Failed to build backend:\n{build_msg}",
            returncode=1,
        )

    upload_message = ""
    if request.files.get("csv") and table_name:
        ok2, upload_message = _save_uploaded_csv(table_name)
        if not ok2:
            return render_template(
                "index.html",
                sql=sql,
                table_name=table_name,
                upload_message="",
                stdout="",
                stderr=upload_message,
                returncode=1,
            )
    elif request.files.get("csv") and not table_name:
        return render_template(
            "index.html",
            sql=sql,
            table_name=table_name,
            upload_message="",
            stdout="",
            stderr="Provide a table name when uploading a CSV.",
            returncode=1,
        )

    rc, out, err = _run_sqlc(sql)
    return render_template(
        "index.html",
        sql=sql,
        table_name=table_name,
        upload_message=upload_message,
        stdout=out,
        stderr=err,
        returncode=rc,
    )


if __name__ == "__main__":
    app.run(host="127.0.0.1", port=5000, debug=True)
