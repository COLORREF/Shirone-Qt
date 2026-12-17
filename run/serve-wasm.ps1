[CmdletBinding()]
param([ValidateRange(1,65535)][int]$Port = 8000)
$ErrorActionPreference = 'Stop'
Write-Host "Static preview: http://127.0.0.1:$Port/ (Ctrl+C to stop)"
& "$PSScriptRoot\server\.venv\Scripts\python.exe" "$PSScriptRoot\server\preview.py" --port $Port
if ($LASTEXITCODE) { throw "Flask exited: $LASTEXITCODE" }
