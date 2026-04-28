$ErrorActionPreference = 'Stop'

Set-Location $PSScriptRoot

New-Item -ItemType Directory -Force -Path build | Out-Null

$flexCmd = Get-Command flex -ErrorAction SilentlyContinue
$flexExe = $null
if ($null -ne $flexCmd) {
  $flexExe = $flexCmd.Source
} else {
  $candidates = @(
    'C:\\Program Files (x86)\\GnuWin32\\bin\\flex.exe',
    'C:\\Program Files\\GnuWin32\\bin\\flex.exe',
    'C:\\GnuWin32\\bin\\flex.exe'
  )
  foreach ($c in $candidates) {
    if (Test-Path $c) { $flexExe = $c; break }
  }
}

if ($null -ne $flexExe) {
  Write-Host "Generating lexer with flex..."
  $outC = Join-Path $PSScriptRoot 'build\lexer_flex.c'
  $inL  = Join-Path $PSScriptRoot 'src\lexer.l'

  if (Test-Path $outC) { Remove-Item -Force $outC }
  $errTxt = Join-Path $PSScriptRoot 'build\\flex_stderr.txt'
  if (Test-Path $errTxt) { Remove-Item -Force $errTxt }

  $p = Start-Process -FilePath $flexExe -ArgumentList @('-i','-t',$inL) -NoNewWindow -Wait -PassThru -RedirectStandardOutput $outC -RedirectStandardError $errTxt
  if ($p.ExitCode -ne 0) {
    if (Test-Path $errTxt) {
      Write-Host (Get-Content $errTxt -Raw)
    }
    throw "flex failed with exit code $($p.ExitCode)"
  }

  $sources = @(
    'src/token.c',
    'src/lexer.c',
    'build/lexer_flex.c',
    'src/parser.c',
    'src/ast.c',
    'src/semantic.c',
    'src/csv.c',
    'src/executor.c',
    'src/main.c'
  )
} else {
  Write-Warning "flex not found on PATH; falling back to src/lexer_manual.c"
  $sources = @(
    'src/token.c',
    'src/lexer_manual.c',
    'src/parser.c',
    'src/ast.c',
    'src/semantic.c',
    'src/csv.c',
    'src/executor.c',
    'src/main.c'
  )
}

$args = @('-std=c99','-O2','-Wall','-Wextra','-Iinclude') + $sources + @('-o','build/sqlc.exe')

Write-Host "gcc $($args -join ' ')"
& gcc @args
if ($LASTEXITCODE -ne 0) {
  throw "gcc failed with exit code $LASTEXITCODE"
}

Write-Host "Built build/sqlc.exe"
