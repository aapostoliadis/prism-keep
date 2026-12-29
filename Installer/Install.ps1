# Prism Keep installer (private use on this PC only).
# Copies the packaged game to a folder of your own, adds Start menu and desktop shortcuts,
# and lists it under Settings > Apps > Installed apps so it can be removed there.
# No administrator rights are needed: everything goes into your own user folders.
param(
    [string]$Source = '',          # folder holding Game.exe (found automatically if left empty)
    [string]$Target = '',          # where to install (default: %LOCALAPPDATA%\Programs\Prism Keep)
    [switch]$NoShortcuts,          # skip the Start menu and desktop shortcuts
    [switch]$NoRegister,           # skip the Installed apps entry
    [switch]$Quiet                 # no "press Enter" pause at the end
)
$ErrorActionPreference = 'Stop'
$AppName = 'Prism Keep'
$RegKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\PrismKeep'

# The version lives in one place: ProjectVersion in Config/DefaultGame.ini. Setup.exe carries a copy
# of it as Version.txt next to this script; run from app\Installer, the ini is read directly.
function Get-PrismVersion([string]$Dir) {
    $txt = Join-Path $Dir 'Version.txt'
    if (Test-Path $txt) { $v = (Get-Content $txt -TotalCount 1).Trim(); if ($v) { return $v } }
    $ini = Join-Path $Dir '..\Config\DefaultGame.ini'
    if (Test-Path $ini) {
        $m = Select-String -Path $ini -Pattern '^\s*ProjectVersion\s*=\s*(\S+)' | Select-Object -First 1
        if ($m) { return $m.Matches[0].Groups[1].Value }
    }
    return ''
}

function Done([int]$Code, [string]$Msg) {
    if ($Msg) { if ($Code -eq 0) { Write-Host $Msg -ForegroundColor Green } else { Write-Host $Msg -ForegroundColor Red } }
    if (-not $Quiet) { [void](Read-Host 'Press Enter to close') }
    exit $Code
}

Write-Host ''
Write-Host "  $AppName - installer" -ForegroundColor Cyan
Write-Host ''

# 1. find the packaged game: next to this script, or in ..\Build\Windows when run from app\Installer
$Here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Source) {
    foreach ($c in @($Here, (Join-Path $Here '..\Build\Windows'), (Join-Path $Here 'Windows'))) {
        if (Test-Path (Join-Path $c 'Game.exe')) { $Source = (Resolve-Path $c).Path; break }
    }
}
if (-not $Source -or -not (Test-Path (Join-Path $Source 'Game.exe'))) {
    Done 1 'Could not find the game (Game.exe). Build the game first, or run this from the folder that holds Game.exe.'
}
if (-not $Target) { $Target = Join-Path $env:LOCALAPPDATA "Programs\$AppName" }
$Target = [System.IO.Path]::GetFullPath($Target)
# safety: the copy below mirrors (robocopy /MIR), which deletes everything else in the target. So only
# mirror into a missing or empty folder, or an existing install; any other folder gets a Prism Keep subfolder.
# PrismKeep.install is written before the copy starts, so a copy that was cut off is still known as ours
$Marker = 'PrismKeep.install'
function Test-PrismInstall([string]$Dir) {
    (Test-Path -LiteralPath (Join-Path $Dir $Marker) -PathType Leaf) -or
    ((Test-Path -LiteralPath (Join-Path $Dir 'Game.exe')) -and (Test-Path -LiteralPath (Join-Path $Dir 'Game\Content\Paks')))
}
function Test-EmptyFolder([string]$Dir) {
    if (-not (Test-Path -LiteralPath $Dir)) { return $true }
    if (-not (Test-Path -LiteralPath $Dir -PathType Container)) { return $false }
    try { -not (Get-ChildItem -LiteralPath $Dir -Force -ErrorAction Stop | Select-Object -First 1) } catch { $false }
}
if (Test-Path -LiteralPath $Target -PathType Leaf) { Done 1 "$Target is a file, not a folder. Pick a folder to install into." }
if (-not (Test-PrismInstall $Target) -and -not (Test-EmptyFolder $Target)) {
    $Target = Join-Path $Target $AppName
    if (-not (Test-PrismInstall $Target) -and -not (Test-EmptyFolder $Target)) {
        Done 1 "$Target already holds other files, so nothing was installed. Pick an empty folder."
    }
}
if ($Target.TrimEnd('\') -ieq $Source.TrimEnd('\')) { Done 1 'The game is already in that folder.' }

Write-Host "  From: $Source"
Write-Host "  To:   $Target"
Write-Host ''

# 2. the game must be closed so its files can be replaced
$Running = Get-Process -Name Game -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($Target, [StringComparison]::OrdinalIgnoreCase) }
if ($Running) { Done 1 "$AppName is running from the install folder. Close it and run the installer again." }

# 3. copy the game. Progress and settings live in %LOCALAPPDATA%\PrismKeep, not here, so nothing is
#    copied for saves; an older install's Game\Saved is left in place (the game imports it once on launch).
Write-Host '  Copying the game (about 1 GB, this can take a minute)...'
try {
    New-Item -ItemType Directory -Force -Path $Target | Out-Null
    Set-Content -LiteralPath (Join-Path $Target $Marker) -Encoding ASCII -Value $AppName
} catch { Done 1 "Could not create $Target ($($_.Exception.Message)). Pick a folder you can write to." }
& robocopy $Source $Target /MIR /NFL /NDL /NJH /NJS /NP /R:2 /W:1 /XD Saved FileOpenOrder /XF 'Manifest_*.txt' 'Install*.bat' 'Install.ps1' $Marker | Out-Null
if ($LASTEXITCODE -ge 8) { Done 1 "Copying failed (robocopy code $LASTEXITCODE)." }
if (-not (Test-Path (Join-Path $Target 'Game.exe'))) { Done 1 'Copying failed: Game.exe is missing in the install folder.' }

# 4. the uninstaller goes into the install folder
$Uninst = Join-Path $Here 'Uninstall.ps1'
if (Test-Path $Uninst) { Copy-Item $Uninst (Join-Path $Target 'Uninstall.ps1') -Force }
$UninstBat = Join-Path $Target 'Uninstall Prism Keep.bat'
Set-Content -Path $UninstBat -Encoding ASCII -Value @(
    '@echo off',
    'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Uninstall.ps1"'
)

# 5. shortcuts
$Exe = Join-Path $Target 'Game.exe'
if (-not $NoShortcuts) {
    $Shell = New-Object -ComObject WScript.Shell
    $Places = @(
        (Join-Path ([Environment]::GetFolderPath('Programs')) "$AppName.lnk"),
        (Join-Path ([Environment]::GetFolderPath('Desktop')) "$AppName.lnk")
    )
    foreach ($p in $Places) {
        $l = $Shell.CreateShortcut($p)
        $l.TargetPath = $Exe
        $l.WorkingDirectory = $Target
        $l.IconLocation = "$Exe,0"
        $l.Description = 'Grow light, fuse your defenders, and hold the six lanes against the Murk'
        $l.Save()
    }
    Write-Host '  Added shortcuts to the Start menu and the desktop.'
}

# 6. Installed apps entry (per user)
if (-not $NoRegister) {
    $SizeKB = [int](((Get-ChildItem $Target -Recurse -File | Measure-Object Length -Sum).Sum) / 1KB)
    New-Item -Path $RegKey -Force | Out-Null
    $Version = Get-PrismVersion $Here
    if (-not $Version) { $Version = (Get-Item $Exe).LastWriteTime.ToString('yyyy.MM.dd') }
    $Props = @{
        DisplayName = $AppName
        DisplayVersion = $Version
        Publisher = 'Prism Keep (private build)'
        InstallLocation = $Target
        DisplayIcon = "$Exe,0"
        UninstallString = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$Target\Uninstall.ps1`""
        QuietUninstallString = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$Target\Uninstall.ps1`" -Quiet"
    }
    foreach ($k in $Props.Keys) { New-ItemProperty -Path $RegKey -Name $k -Value $Props[$k] -PropertyType String -Force | Out-Null }
    New-ItemProperty -Path $RegKey -Name EstimatedSize -Value $SizeKB -PropertyType DWord -Force | Out-Null
    New-ItemProperty -Path $RegKey -Name NoModify -Value 1 -PropertyType DWord -Force | Out-Null
    New-ItemProperty -Path $RegKey -Name NoRepair -Value 1 -PropertyType DWord -Force | Out-Null
    Write-Host '  Listed under Settings > Apps > Installed apps.'
}

Done 0 "  Installed. Start $AppName from the Start menu or the desktop shortcut."
