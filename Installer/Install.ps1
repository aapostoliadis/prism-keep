# Prism Keep installer (private use on this PC only).
# Copies the packaged game to a folder of your own, adds Start menu and desktop shortcuts,
# and lists it under Settings > Apps > Installed apps so it can be removed there.
# No administrator rights are needed: everything goes into your own user folders.
param(
    [string]$Source = '',          # folder holding Game.exe (found automatically if left empty)
    [string]$Target = '',          # where to install (default: %LOCALAPPDATA%\Programs\Prism Keep)
    [switch]$NoShortcuts,          # skip the Start menu and desktop shortcuts
    [switch]$NoRegister,           # skip the Installed apps entry
    [switch]$NoPrereq,             # skip installing the bundled Visual C++ runtime
    [switch]$Quiet                 # no "press Enter" pause at the end
)
$ErrorActionPreference = 'Stop'
$AppName = 'Prism Keep'
$RegKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\PrismKeep'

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
if ($Target.TrimEnd('\') -ieq $Source.TrimEnd('\')) { Done 1 'The game is already in that folder.' }

Write-Host "  From: $Source"
Write-Host "  To:   $Target"
Write-Host ''

# 2. the game must be closed so its files can be replaced
$Running = Get-Process -Name Game -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($Target, [StringComparison]::OrdinalIgnoreCase) }
if ($Running) { Done 1 "$AppName is running from the install folder. Close it and run the installer again." }

# 3. copy the game. Your saved speed and high scores in the install folder are kept;
#    on a first install the ones from the build folder are brought along.
Write-Host '  Copying the game (about 1 GB, this can take a minute)...'
New-Item -ItemType Directory -Force -Path $Target | Out-Null
& robocopy $Source $Target /MIR /NFL /NDL /NJH /NJS /NP /R:2 /W:1 /XD Saved FileOpenOrder /XF 'Manifest_*.txt' 'Install*.bat' 'Install.ps1' | Out-Null
if ($LASTEXITCODE -ge 8) { Done 1 "Copying failed (robocopy code $LASTEXITCODE)." }
$SrcSaved = Join-Path $Source 'Game\Saved'
$DstSaved = Join-Path $Target 'Game\Saved'
if ((Test-Path $SrcSaved) -and -not (Test-Path $DstSaved)) {
    & robocopy $SrcSaved $DstSaved *.txt *.csv /NFL /NDL /NJH /NJS /NP /R:2 /W:1 | Out-Null
}
if (-not (Test-Path (Join-Path $Target 'Game.exe'))) { Done 1 'Copying failed: Game.exe is missing in the install folder.' }

# 3b. install the Visual C++ runtime the game needs (bundled with the game; nothing is downloaded).
#     UEPrereqSetup checks what is already present and exits quickly when nothing is needed, so this
#     is a no-op on PCs that already have the runtime. The first install on a fresh PC may show a
#     one-time Windows admin prompt. Never fatal: a failure here only prints how to run it by hand.
if (-not $NoPrereq) {
    $Prereq = Join-Path $Target 'Engine\Extras\Redist\en-us\UEPrereqSetup_x64.exe'
    if (Test-Path $Prereq) {
        Write-Host '  Making sure the Visual C++ runtime is installed...'
        try {
            $pp = Start-Process -FilePath $Prereq -ArgumentList '/quiet','/norestart' -Wait -PassThru
            if ($pp.ExitCode -eq 0 -or $pp.ExitCode -eq 3010) {
                Write-Host '  Runtime is ready.' -ForegroundColor Green
            } else {
                Write-Host "  Runtime installer returned code $($pp.ExitCode). If the game will not start, run this once:" -ForegroundColor Yellow
                Write-Host "    $Prereq" -ForegroundColor Yellow
            }
        } catch {
            Write-Host '  Could not run the runtime installer automatically. If the game will not start, run this once:' -ForegroundColor Yellow
            Write-Host "    $Prereq" -ForegroundColor Yellow
        }
    }
}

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
    $Props = @{
        DisplayName = $AppName
        DisplayVersion = (Get-Item $Exe).LastWriteTime.ToString('yyyy.MM.dd')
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
