# Prism Keep uninstaller: removes the installed game folder, its shortcuts and its Installed apps entry.
# The build folder you installed from is not touched.
param(
    [string]$Target = '',     # install folder (default: the folder this script is in, if it holds Game.exe)
    [switch]$Quiet            # no questions or pauses
)
$ErrorActionPreference = 'Stop'
$AppName = 'Prism Keep'
$RegKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\PrismKeep'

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
    $a = Read-Host "Remove $AppName from $Target, including its high scores? (y/n)"
    if ($a -notmatch '^[yY]') { Done 0 'Nothing was removed.' }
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

Set-Location $env:TEMP
Remove-Item $Target -Recurse -Force
Done 0 "$AppName was removed."
