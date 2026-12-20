# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-04; change history: git.
# Bootstrap the flipchiptester toolchain on Windows 11 (per-user, no admin).
# Decided 2026-11-04: nothing is vendored in-tree; each OS bootstraps once.
# After the Python install, open a NEW shell and run this script again to
# install the packages (PATH changes don't reach the current shell).

$ErrorActionPreference = "Stop"

# 1. Python: must NOT be the MS Store build (vvp cannot load its DLL —
#    MSIX blocks LoadLibrary from WindowsApps, verified 2026-11-04).
$py = Get-Command python -ErrorAction SilentlyContinue
if ($py -and $py.Source -notmatch "WindowsApps") {
    Write-Host "OK: non-Store Python at $($py.Source)"
    python -m pip install -r "$PSScriptRoot\requirements.txt"
} else {
    Write-Host "Installing python.org Python 3.13 (per-user)..."
    winget install --id Python.Python.3.13 --exact --accept-package-agreements `
        --custom "InstallAllUsers=0 PrependPath=1 Include_launcher=1"
    Write-Host ">>> Open a NEW shell and run this script again for the pip step."
}

# 2. Icarus Verilog: PATH or the C:\iverilog fallback known to fct_paths.
if (Get-Command iverilog -ErrorAction SilentlyContinue) {
    Write-Host "OK: iverilog on PATH"
} elseif (Test-Path "C:\iverilog\bin\iverilog.exe") {
    Write-Host "OK: Icarus at C:\iverilog (tools find it via fct_paths)"
} else {
    Write-Host "Installing Icarus Verilog to C:\iverilog..."
    winget install --id Icarus.Verilog --exact --location C:\iverilog --silent
}
