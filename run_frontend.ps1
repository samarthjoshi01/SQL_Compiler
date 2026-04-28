$ErrorActionPreference = 'Stop'

Set-Location $PSScriptRoot

$venvPython = Join-Path (Split-Path $PSScriptRoot -Parent) ".venv\Scripts\python.exe"
$python = "python"
if (Test-Path $venvPython) {
  $python = $venvPython
}

if (-not (Test-Path build\sqlc.exe)) {
  Write-Host "Backend not built; building..."
  powershell -ExecutionPolicy Bypass -File .\build.ps1 | Out-Host
}

Write-Host "Starting frontend at http://127.0.0.1:5000/"

$env:FLASK_APP = "frontend/app.py"
$env:FLASK_ENV = "development"
$env:FLASK_DEBUG = "1"

# Open in your default external browser (Edge/Chrome/etc.)
Start-Process "http://127.0.0.1:5000/" | Out-Null

& $python -m flask run --host 127.0.0.1 --port 5000
