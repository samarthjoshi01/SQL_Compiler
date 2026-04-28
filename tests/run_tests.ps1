$ErrorActionPreference = 'Stop'

Push-Location $PSScriptRoot\..

if (-not (Test-Path build\sqlc.exe)) {
  Write-Host "Building..."
  powershell -ExecutionPolicy Bypass -File .\build.ps1 | Out-Host
}

$queries = @(
  "examples/query_select_all.sql",
  "examples/query_select_where.sql",
  "examples/query_numeric_where.sql",
  "examples/query_inner_join.sql"
)

foreach ($q in $queries) {
  Write-Host "\n=== $q ==="
  build\sqlc.exe $q | Out-Host
}

Pop-Location

