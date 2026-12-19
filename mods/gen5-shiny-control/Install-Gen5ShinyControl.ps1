param(
    [ValidateSet("Black", "White")]
    [string]$GameProfile = "Black"
)

$ErrorActionPreference = "Stop"
$source = Join-Path $PSScriptRoot "gen5-shiny-control"
if (-not (Test-Path (Join-Path $source "eidos_mod.txt"))) {
    throw "The mod package folder was not found beside this installer: $source"
}

$profilesRoot = Join-Path $env:APPDATA "eidos\profiles"
$profileRoot = Join-Path $profilesRoot $GameProfile
$modsRoot = Join-Path $profileRoot "mods"
$destination = Join-Path $modsRoot "gen5-shiny-control"

if (-not (Test-Path $profileRoot)) {
    $available = @()
    if (Test-Path $profilesRoot) {
        $available = Get-ChildItem -Path $profilesRoot -Directory | Select-Object -ExpandProperty Name
    }
    if ($available.Count -gt 0) {
        throw "The Eidos '$GameProfile' profile was not found. Available profiles: $($available -join ', '). Run again with -GameProfile <name>."
    }
    throw "Eidos profile '$GameProfile' was not found at '$profileRoot'. Launch Pokémon $GameProfile in Eidos once, close Eidos, then run this installer again."
}

New-Item -ItemType Directory -Force -Path $modsRoot | Out-Null
New-Item -ItemType Directory -Force -Path $destination | Out-Null
Copy-Item -Path (Join-Path $source "*") -Destination $destination -Recurse -Force

Write-Host ""
Write-Host "Gen 5 Shiny Control installed successfully." -ForegroundColor Green
Write-Host "Profile: $GameProfile"
Write-Host "Location: $destination"
Write-Host "Restart Eidos if it is currently open."
