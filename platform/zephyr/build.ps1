param(
    [Parameter(Mandatory = $false)]
    [string]$WakesRoot = "C:\sp1-ws\wakes-sp1"
)

$ErrorActionPreference = "Stop"

if ($WakesRoot -match "\s") {
    throw "Zephyr workspace paths must not contain spaces. Move Wakes to a path such as C:\sp1-ws\wakes-sp1."
}

$boardDts = Join-Path $WakesRoot "boards\teenageengineering\stem_player\stem_player.dts"
if (-not (Test-Path $boardDts)) {
    throw "Wakes SP-1 board definition not found at '$boardDts'. Clone Worldwave/Wakes to the supplied path."
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
if ($repoRoot -match "\\s") {
    throw "The Stemware checkout path must not contain spaces for this Zephyr build."
}
$boardRoot = (Resolve-Path $WakesRoot).Path.Replace("\", "/")
$application = Join-Path $repoRoot "platform\zephyr"

Write-Host "Building Stemware's compile-only Zephyr scaffold."
Write-Host "Board definition: $boardRoot"
Write-Host "No firmware image is enabled or approved for flashing."

west build -p always -b stem_player $application -- "-DBOARD_ROOT=$boardRoot"
if ($LASTEXITCODE -ne 0) {
    throw "Zephyr scaffold build failed with exit code $LASTEXITCODE."
}
