param(
    [string]$ProfilesRoot = (Join-Path $env:APPDATA "eidos\profiles")
)

$ErrorActionPreference = "Stop"
if (Get-Process -Name eidos -ErrorAction SilentlyContinue) {
    throw "Close Eidos completely before applying the odds update."
}
$settingsSource = Join-Path $PSScriptRoot "settings.txt"
$fixedRow = 'option shiny.odds int "Shiny odds: 1/512 (fixed)" 4 4 4 ?shiny.odds!=4'
if (-not (Test-Path -LiteralPath $settingsSource -PathType Leaf) -or
    -not ([IO.File]::ReadAllText($settingsSource).Contains($fixedRow))) {
    throw "The fixed settings.txt was not found beside this updater. Extract the whole ZIP first."
}

function Test-Gen5Mod([string]$Root) {
    $manifest = Join-Path $Root "eidos_mod.txt"
    $dll = Join-Path $Root "gen5_shiny_control.dll"
    if (-not (Test-Path -LiteralPath $manifest -PathType Leaf) -or
        -not (Test-Path -LiteralPath $dll -PathType Leaf)) { return $false }
    $text = [IO.File]::ReadAllText($manifest)
    return ($text -match '(?m)^name\s*=\s*Gen 5 Shiny Control\s*$' -and
            $text -match '(?m)^settings\s*=\s*settings\.txt\s*$' -and
            $text -match '(?m)^code\s*=\s*gen5_shiny_control\.dll\s*$')
}

function Backup-Once([string]$Path) {
    $backup = "$Path.before-1-512.bak"
    if ((Test-Path -LiteralPath $Path -PathType Leaf) -and
        -not (Test-Path -LiteralPath $backup)) {
        Copy-Item -LiteralPath $Path -Destination $backup
    }
}

function Set-FixedOdds([string]$Root) {
    if (-not (Test-Gen5Mod $Root)) { throw "Unexpected mod format: $Root" }
    $settings = Join-Path $Root "settings.txt"
    $manifest = Join-Path $Root "eidos_mod.txt"
    Backup-Once $settings
    Backup-Once $manifest
    Copy-Item -LiteralPath $settingsSource -Destination $settings -Force
    $text = [IO.File]::ReadAllText($manifest)
    $text = [regex]::Replace($text, '(?m)^description[ \t]*=[^\r\n]*',
        'description = Fixed 1/512 shiny odds and shiny-lock removal for Pokemon Black and White.')
    [IO.File]::WriteAllText($manifest, $text)
    Write-Host "Locked to 1/512: $Root" -ForegroundColor Green
}

$black = Join-Path $ProfilesRoot "Black\mods\gen5-shiny-control"
$white = Join-Path $ProfilesRoot "White\mods\gen5-shiny-control"
$bundled = @()
foreach ($dir in @($PSScriptRoot, (Split-Path -Parent $PSScriptRoot))) {
    if (Test-Path -LiteralPath (Join-Path $dir "eidos.exe") -PathType Leaf) {
        $candidate = Join-Path $dir "mods\gen5-shiny-control"
        if (Test-Gen5Mod $candidate) { $bundled += $candidate }
    }
}

# The existing mod package is the authorized source. Never copy saves,
# per-profile choices, diagnostics, or any executable from the game itself.
$source = $null
foreach ($candidate in (@($black, $white) + $bundled)) {
    if (Test-Gen5Mod $candidate) { $source = $candidate; break }
}
if ($null -eq $source) {
    throw "Gen 5 Shiny Control was not found. Install the working Eidos test build's mod first."
}
# Validate both destinations before modifying either one.
foreach ($target in @($black, $white)) {
    if ((Test-Path -LiteralPath $target) -and -not (Test-Gen5Mod $target)) {
        throw "An incomplete or different mod is present at '$target'. No changes made."
    }
}
foreach ($target in @($black, $white)) {
    if (-not (Test-Path -LiteralPath $target)) {
        New-Item -ItemType Directory -Path $target -Force | Out-Null
        foreach ($file in @("eidos_mod.txt", "gen5_shiny_control.dll", "README.md")) {
            $from = Join-Path $source $file
            if (Test-Path -LiteralPath $from -PathType Leaf) {
                Copy-Item -LiteralPath $from -Destination (Join-Path $target $file)
            }
        }
        Write-Host "Prepared missing Gen 5 mod for: $target"
    }
    Set-FixedOdds $target
}
foreach ($target in ($bundled | Select-Object -Unique)) { Set-FixedOdds $target }

Write-Host ""
Write-Host "Black and White are configured for fixed 1/512 odds." -ForegroundColor Green
Write-Host "No Eidos executable, saves, encounter counts, or other mods were changed."
Write-Host "If Gen 5 Shiny Control is not yet enabled in White, enable it from the title-screen Mods menu."
Write-Host "On the next encounter, the diagnostic should show odds=1/512 threshold=128."
