$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

Get-Process MemoryOrb -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 800

dotnet publish MemoryOrb.csproj -c Release -r win-x64 --self-contained true `
  -p:PublishSingleFile=true -p:IncludeAllContentForSelfExtract=true `
  -p:EnableCompressionInSingleFile=false -p:DebugType=none -o "build/installer_payload"

dotnet publish MemoryOrb.csproj -c Release -r win-x64 --self-contained true `
  -p:PublishSingleFile=true -p:IncludeAllContentForSelfExtract=true `
  -p:EnableCompressionInSingleFile=true -p:DebugType=none -o "build/single_extract"

New-Item -ItemType Directory -Force -Path "dist" | Out-Null
Copy-Item -Force "build/single_extract/MemoryOrb.exe" "dist/霞云内存球_便携版.exe"

$iscc = "C:\Program Files (x86)\Inno Setup 7\ISCC.exe"
for ($i = 1; $i -le 5; $i++) {
  & $iscc (Join-Path $root "installer/MemoryOrb.iss")
  if ($LASTEXITCODE -eq 0) { break }
  Start-Sleep -Seconds 3
}
if ($LASTEXITCODE -ne 0) { throw "ISCC compile failed" }

Get-ChildItem "dist" | Select-Object Name, @{N = "MB"; E = { [math]::Round($_.Length / 1MB, 2) } }
