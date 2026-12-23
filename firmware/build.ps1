# compiles all three deltavr nice!nano (nrf52840) firmware targets and generates uf2 images
param(
  [ValidateSet('all', 'headset', 'controller-left', 'controller-right')]
  [string]$Target = 'all'
)

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$commonLib = Join-Path $root 'common'
$buildRoot = Join-Path $root 'build'
$fqbn = 'adafruit:nrf52:pca10056'

$cliCmd = Get-Command arduino-cli -ErrorAction SilentlyContinue
if ($cliCmd) {
  $cli = $cliCmd.Source
} else {
  $cli = Join-Path $env:LOCALAPPDATA 'Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
}
if (-not (Test-Path $cli)) {
  throw 'arduino-cli not found on PATH or inside Arduino IDE'
}

$py = Join-Path $env:LOCALAPPDATA 'Python\bin\python.exe'
if (-not (Test-Path $py)) {
  $pyCmd = Get-Command python -ErrorAction SilentlyContinue
  if ($pyCmd -and $pyCmd.Source -notmatch 'WindowsApps') {
    $py = $pyCmd.Source
  }
}
$uf2Conv = Get-ChildItem -Path (Join-Path $env:LOCALAPPDATA 'Arduino15\packages\adafruit\hardware\nrf52') -Filter 'uf2conv.py' -Recurse -ErrorAction SilentlyContinue |
  Select-Object -First 1 -ExpandProperty FullName

$targets = if ($Target -eq 'all') {
  @('headset', 'controller-left', 'controller-right')
} else {
  @($Target)
}

foreach ($t in $targets) {
  $sketchDir = Join-Path $root $t
  $outDir = Join-Path $buildRoot $t
  New-Item -ItemType Directory -Force -Path $outDir | Out-Null

  Write-Host "=== building $t ($fqbn) ==="
  & $cli compile `
    --fqbn $fqbn `
    --library $commonLib `
    --warnings all `
    --output-dir $outDir `
    $sketchDir
  if ($LASTEXITCODE -ne 0) {
    throw "build failed for $t"
  }

  $hexFile = Join-Path $outDir "$t.ino.hex"
  $uf2File = Join-Path $outDir "$t.uf2"
  if ($uf2Conv -and (Test-Path $py) -and (Test-Path $hexFile)) {
    & $py $uf2Conv $hexFile -c -f 0xADA52840 -o $uf2File
    if ($LASTEXITCODE -ne 0) {
      throw "uf2 conversion failed for $t"
    }
  }
}

Write-Host "done. outputs in $buildRoot"
