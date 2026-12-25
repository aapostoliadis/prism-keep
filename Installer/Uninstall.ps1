# Prism Keep uninstaller: removes the installed game folder, its shortcuts and its Installed apps entry.
# The build folder you installed from is not touched. Saved progress (%LOCALAPPDATA%\PrismKeep) is kept
# unless you answer yes when asked, or pass -RemoveSaves.
param(
    [string]$Target = '',     # install folder (default: the folder this script is in, if it holds Game.exe)
    [switch]$Quiet,           # no questions or pauses (saves are kept unless -RemoveSaves is given too)
    [switch]$RemoveSaves      # also delete the saved progress
)
$ErrorActionPreference = 'Stop'
$AppName = 'Prism Keep'
$RegKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\PrismKeep'
$SaveDir = Join-Path $env:LOCALAPPDATA 'PrismKeep'

function Done([int]$Code, [string]$Msg) {
    if ($Msg) { if ($Code -eq 0) { Write-Host $Msg -ForegroundColor Green } else { Write-Host $Msg -ForegroundColor Red } }
    if (-not $Quiet) { [void](Read-Host 'Press Enter to close') }
    exit $Code
}

$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Target) {
    if (Test-Path (Join-Path $Here 'Game.exe')) { $Target = $Here }
    elseif (Test-Path $RegKey) { $Target = (Get-ItemProperty $RegKey).InstallLocation }
}
if (-not $Target -or -not (Test-Path (Join-Path $Target 'Game.exe'))) { Done 1 'Could not find an installed copy of the game.' }
$Target = [System.IO.Path]::GetFullPath($Target)

# safety: only remove a folder that really is a Prism Keep install
if (-not (Test-Path (Join-Path $Target 'Uninstall.ps1')) -or -not (Test-Path (Join-Path $Target 'Game\Content\Paks'))) {
    Done 1 "$Target does not look like an installed copy of $AppName, so nothing was removed."
}
if (Get-Process -Name Game -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($Target, [StringComparison]::OrdinalIgnoreCase) }) {
    Done 1 "$AppName is running. Close it and try again."
}
if (-not $Quiet) {
    $a = Read-Host "Remove $AppName from $Target? (y/n)"
    if ($a -notmatch '^[yY]') { Done 0 'Nothing was removed.' }
    if (-not $RemoveSaves) {
        $a = Read-Host "Also delete your saved progress and high scores in $SaveDir? (y/N)"
        $RemoveSaves = $a -match '^[yY]'
    }
}

foreach ($p in @(
    (Join-Path ([Environment]::GetFolderPath('Programs')) "$AppName.lnk"),
    (Join-Path ([Environment]::GetFolderPath('Desktop')) "$AppName.lnk"))) {
    if (Test-Path $p) {
        $l = (New-Object -ComObject WScript.Shell).CreateShortcut($p)
        if ($l.TargetPath -and $l.TargetPath.StartsWith($Target, [StringComparison]::OrdinalIgnoreCase)) { Remove-Item $p -Force }
    }
}
if ((Test-Path $RegKey) -and ((Get-ItemProperty $RegKey).InstallLocation -ieq $Target)) { Remove-Item $RegKey -Recurse -Force }

# saves from builds that kept them inside the install folder: copied out first (as the game does on its
# first launch) when the save folder has none yet, so removing the install folder never takes progress with it
$OldSaves = @(Get-ChildItem (Join-Path $Target 'Game\Saved') -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.txt', '.csv' })
if (-not $RemoveSaves -and $OldSaves.Count -and -not (Get-ChildItem $SaveDir -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.txt', '.csv' })) {
    New-Item -ItemType Directory -Force $SaveDir | Out-Null
    $OldSaves | Copy-Item -Destination $SaveDir
}

Set-Location $env:TEMP
Remove-Item $Target -Recurse -Force
if ($RemoveSaves) {
    if (Test-Path $SaveDir) { Remove-Item $SaveDir -Recurse -Force }
    Done 0 "$AppName and its saved progress were removed."
}
Done 0 "$AppName was removed. Your saved progress is kept in $SaveDir."
