# --- Version ------------------------------------------------------------
# build_windows.ps1 1.0.47
# --- Version history ----------------------------------------------------
# v1.0.47: The logo for models without a photo (art\models\denon.svg) goes into the program folder
# v1.0.46: The receiver photos (art\models\*.png) go into the program folder; the WebP originals do not
# v1.0.45: The application icon is art/denon-remote.svg (G-51), also in the window and the About box; the tray keeps its theme icons
# v1.0.43: The Noto Sans fonts (fonts\) go into the program folder: the app uses them
# v1.0.35: The setup's name uses hyphens
# v1.0.34: LICENSE goes into the program folder: the About box shows it
# v0.0.33: The icon folders art\icons-dark and art\icons-light go into the program folder
# v0.0.32: The four icons the app uses (app and tray, dark and light) go into the program folder
# v0.0.30: Initial: the Windows program folder and setup of Denon Remote
#
# Builds dist\denon-remote-<version>-x64-setup.exe on Windows: Nuitka makes the program folder (its own Python and Qt,
# so nothing else needs to be installed), Inno Setup 6 makes the setup with a Start menu entry and an uninstaller.
# Run from any folder:  powershell -NoProfile -ExecutionPolicy Bypass -File packaging\build_windows.ps1
# Needs Python 3.14 (the py launcher) and Inno Setup 6.
$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $PSScriptRoot
$Version = (Select-String -Path "$Root\pyproject.toml" -Pattern '^version = "(.*)"').Matches[0].Groups[1].Value
$Build = "$Root\build\windows"
$Venv = "$Build\venv"
$Python = "$Venv\Scripts\python.exe"

if (Test-Path $Build) { Remove-Item -Recurse -Force $Build }
New-Item -ItemType Directory -Force -Path $Build, "$Root\dist" | Out-Null

py -3.14 -m venv $Venv
if ($LASTEXITCODE -ne 0) { throw "Python 3.14 could not make the build venv" }
& $Python -m pip install --quiet --upgrade pip
# Nuitka 4.3 corrupts compiled inner functions with PySide6 and Python 3.14 (startup crash, Nuitka issue 4081); 4.2.2 is
# the last good version. The same versions as the Linux build.
& $Python -m pip install --quiet nuitka==4.2.2 ordered-set zstandard PySide6==6.12.0
if ($LASTEXITCODE -ne 0) { throw "pip install failed" }

# The start menu icon, as .ico for the program file and the setup.
$Icon = "$Build\denon-remote.ico"
& $Python "$Root\packaging\make_windows_icon.py" "$Root\art\denon-remote.svg" $Icon
if ($LASTEXITCODE -ne 0) { throw "the icon could not be made" }

& $Python -m nuitka `
    --mode=standalone `
    --assume-yes-for-downloads `
    --enable-plugin=pyside6 `
    --include-qt-plugins=sensible `
    --include-data-files="$Root\art\denon-remote.svg=art\denon-remote.svg" `
    --include-data-files="$Root\art\denon-remote-icon-dark.svg=art\denon-remote-icon-dark.svg" `
    --include-data-files="$Root\art\denon-remote-icon-light.svg=art\denon-remote-icon-light.svg" `
    --include-data-files="$Root\art\denon-remote-tray-dark.svg=art\denon-remote-tray-dark.svg" `
    --include-data-files="$Root\art\denon-remote-tray-light.svg=art\denon-remote-tray-light.svg" `
    --include-data-dir="$Root\art\icons-dark=art\icons-dark" `
    --include-data-dir="$Root\art\icons-light=art\icons-light" `
    --include-data-files="$Root\pyproject.toml=pyproject.toml" `
    --include-data-files="$Root\LICENSE=LICENSE" `
    --include-data-dir="$Root\fonts=fonts" `
    --include-data-files="$Root\art\models\*.png=art\models\" `
    --include-data-files="$Root\art\models\denon.svg=art\models\denon.svg" `
    --windows-console-mode=disable `
    --windows-icon-from-ico=$Icon `
    --product-name="Denon Remote" `
    --company-name="Denon Remote" `
    --file-description="Denon Remote" `
    --product-version=$Version `
    --file-version=$Version `
    --output-dir=$Build `
    --output-filename=denon-remote.exe `
    "$Root\denon_remote.py"
if ($LASTEXITCODE -ne 0) { throw "Nuitka failed" }
# Nuitka names the folder after the script; the setup expects denon-remote.dist.
Rename-Item "$Build\denon_remote.dist" "denon-remote.dist"
foreach ($Needed in "art\denon-remote-icon-dark.svg", "art\denon-remote-icon-light.svg", "art\denon-remote-tray-dark.svg", "art\denon-remote-tray-light.svg",
        "art\icons-dark\theme.svg", "art\icons-light\theme.svg", "pyproject.toml", "LICENSE",
        "fonts\NotoSans-Regular.ttf", "fonts\NotoSans-Bold.ttf", "fonts\OFL.txt", "art\models\AVC-X3900H.png", "art\models\denon.svg") {
    if (-not (Test-Path "$Build\denon-remote.dist\$Needed")) { throw "$Needed is missing from the program folder" }
}

# The program folder must start on its own, without the system's Python: still running after 8 seconds is a pass.
# --show is left out, so no window appears; only the tray icon does, for those 8 seconds.
$Started = Start-Process -FilePath "$Build\denon-remote.dist\denon-remote.exe" -PassThru
Start-Sleep -Seconds 8
if ($Started.HasExited) { throw "the program stopped by itself within 8 seconds (exit $($Started.ExitCode))" }
Stop-Process -Id $Started.Id -Force
Write-Host "The program folder starts and keeps running."

$Iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
          "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $Iscc) { throw "Inno Setup 6 (ISCC.exe) was not found" }
& $Iscc /Q "/DVersion=$Version" "/DSource=$Build\denon-remote.dist" "/DIcon=$Icon" "/O$Root\dist" `
    "$Root\packaging\denon-remote.iss"
if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed" }
Write-Host "Built: $Root\dist\denon-remote-${Version}-x64-setup.exe"
