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
if ($repoRoot -match "\s") {
    throw "The Stemware checkout path must not contain spaces for this Zephyr build."
}
$workspaceRoot = Split-Path (Resolve-Path $WakesRoot).Path -Parent
$westConfig = Join-Path $workspaceRoot ".west\config"
if (-not (Test-Path $westConfig)) {
    throw "Zephyr west workspace not found at '$workspaceRoot'. Run west init/update in the parent of WakesRoot first."
}
$boardRoot = (Resolve-Path $WakesRoot).Path.Replace("\", "/")
$application = Join-Path $repoRoot "platform\zephyr"
$overlay = (Resolve-Path (Join-Path $application "prj_hardware_preflight.conf")).Path.Replace("\", "/")
$partitionOverlay = (Resolve-Path (Join-Path $application "sp1-marisko-safe-partition.overlay")).Path.Replace("\", "/")
$defaultBuild = Join-Path $repoRoot "build-zephyr-default"
$hardwareBuild = Join-Path $repoRoot "build-zephyr-hardware-preflight"

Write-Host "Installing the ELF safety-check dependency."
python -m pip install -r (Join-Path $application "tests\requirements.txt")
if ($LASTEXITCODE -ne 0) {
    throw "Could not install pyelftools; image-layout checks cannot run."
}

Write-Host "Running Stemware static safety checks."
python (Join-Path $application "tests\check_safety.py")
if ($LASTEXITCODE -ne 0) {
    throw "Stemware safety checks failed with exit code $LASTEXITCODE."
}

Push-Location $workspaceRoot
try {
    Write-Host "Building default inert Zephyr configuration."
    Write-Host "Board definition: $boardRoot"
    west build -p always -b stem_player -d $defaultBuild $application -- "-DBOARD_ROOT=$boardRoot" "-DDTC_OVERLAY_FILE=$partitionOverlay"
    if ($LASTEXITCODE -ne 0) {
        throw "Default Zephyr build failed with exit code $LASTEXITCODE."
    }

    Write-Host "Building opt-in Marisko hardware runtime as a compile-only preflight."
    Write-Host "The overlay explicitly disables BIN/HEX output; this does not create a flashable image."
    west build -p always -b stem_player -d $hardwareBuild $application -- "-DBOARD_ROOT=$boardRoot"  "-DOVERLAY_CONFIG=$overlay" "-DDTC_OVERLAY_FILE=$partitionOverlay"
    if ($LASTEXITCODE -ne 0) {
        throw "Hardware runtime preflight failed with exit code $LASTEXITCODE."
    }
}
finally {
    Pop-Location
}

Write-Host "Checking linked image placement and ensuring no formatter is linked."
python (Join-Path $application "tests\check_image_layout.py") $defaultBuild
if ($LASTEXITCODE -ne 0) {
    throw "Default build failed the SP-1 image-layout safety check."
}
python (Join-Path $application "tests\check_image_layout.py") $hardwareBuild
if ($LASTEXITCODE -ne 0) {
    throw "Hardware preflight failed the SP-1 image-layout safety check."
}

foreach ($buildDir in @($defaultBuild, $hardwareBuild)) {
    $zephyrOut = Join-Path $buildDir "zephyr"
    if (-not (Test-Path $zephyrOut)) {
        throw "Expected Zephyr output directory not found: $zephyrOut"
    }
    $images = Get-ChildItem -Path $zephyrOut -File | Where-Object { $_.Extension -in @(".bin", ".hex") }
    if ($images.Count -gt 0) {
        throw "Unexpected flashable BIN/HEX output found in '$zephyrOut'. No image is approved for flashing."
    }
}

Write-Host "PASS: both Zephyr configurations compile and no BIN/HEX firmware image was generated."
Write-Host "Do not flash experimental builds; physical SP-1 validation is still outstanding."
