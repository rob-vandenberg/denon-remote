; SPDX-License-Identifier: AGPL-3.0-only
;
; Denon Remote, a system tray remote control for Denon AV receivers.
; Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
;
; --- Version ------------------------------------------------------------
; denon-remote.iss 2.0.52
;
; --- Version history ----------------------------------------------------
; v2.0.52: Initial release
;
; What the Windows setup holds. Everything it needs is handed to it by build.bat, so no path of any machine is
; written down here.

#ifndef ChronoVersion
  #error Run this through build.bat, which works out the version
#endif
#ifndef RuntimeInstaller
  #error Run this through build.bat, which finds the C++ runtime
#endif

; The version of the compiler's own runtime library, read when the setup is made, so the setup knows what "older"
; means on the machine it installs on.
#define RuntimeMajor 0
#define RuntimeMinor 0
#define RuntimeRevision 0
#define RuntimeBuild 0
#define RuntimeVersion ParseVersion(RuntimeLibrary, RuntimeMajor, RuntimeMinor, RuntimeRevision, RuntimeBuild)
#if RuntimeVersion == ""
  #error The version of the C++ runtime library cannot be read
#endif

[Setup]
; The same as the Python version's, and never changed: Windows knows an update and the uninstaller by it.
AppId={{004E18D7-0BA3-4108-8FEE-FFCA05667666}
AppName=Denon Remote
AppVersion={#ChronoVersion}
AppVerName=Denon Remote {#ChronoVersion}
AppPublisher=Rob Vandenberg
VersionInfoVersion={#ChronoVersion}
DefaultDirName={autopf}\Denon Remote
DefaultGroupName=Denon Remote
DisableProgramGroupPage=yes
LicenseFile={#ProjectRoot}\LICENSE
OutputDir={#OutDir}
OutputBaseFilename=denon-remote-{#ChronoVersion}-x64-setup
SetupIconFile={#ProjectRoot}\packaging\icons\denon-remote.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
UninstallDisplayIcon={app}\denon-remote.exe
UninstallDisplayName=Denon Remote
; All users or just me: Inno's own page asks.
PrivilegesRequiredOverridesAllowed=dialog
; A running Denon Remote is closed before its files are replaced.
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Put a shortcut on the desktop"; GroupDescription: "Shortcuts:"; Flags: unchecked

[InstallDelete]
; The parts of the Python version (up to 1.0.51) in the same folder. Its older copy of Microsoft's C++ runtime above all:
; Windows would load that one instead of the system's, and this program would crash as it starts.
Type: filesandordirs; Name: "{app}\PySide6"
Type: filesandordirs; Name: "{app}\shiboken6"
Type: files; Name: "{app}\*.pyd"
Type: files; Name: "{app}\python3*.dll"
Type: files; Name: "{app}\pyside6*.dll"
Type: files; Name: "{app}\shiboken6*.dll"
Type: files; Name: "{app}\libffi-8.dll"
Type: files; Name: "{app}\libcrypto-3.dll"
Type: files; Name: "{app}\libssl-3.dll"
Type: files; Name: "{app}\msvcp140*.dll"
Type: files; Name: "{app}\vcruntime140*.dll"
Type: files; Name: "{app}\qt6pdf.dll"
Type: files; Name: "{app}\pyproject.toml"

[Files]
; The program and everything windeployqt put beside it, the licences among it. Not its copy of Microsoft's runtime
; installer: that one is below.
Source: "{#Staging}\*"; DestDir: "{app}"; Excludes: "vc_redist.x64.exe"; Flags: ignoreversion recursesubdirs createallsubdirs
; What the program reads while it runs: its icons, the receiver photos, its fonts and the licence.
Source: "{#ProjectRoot}\art\*.svg"; DestDir: "{app}\art"; Flags: ignoreversion
Source: "{#ProjectRoot}\art\icons-dark\*.svg"; DestDir: "{app}\art\icons-dark"; Flags: ignoreversion
Source: "{#ProjectRoot}\art\icons-light\*.svg"; DestDir: "{app}\art\icons-light"; Flags: ignoreversion
Source: "{#ProjectRoot}\art\models\*.png"; DestDir: "{app}\art\models"; Flags: ignoreversion
Source: "{#ProjectRoot}\art\models\denon.svg"; DestDir: "{app}\art\models"; Flags: ignoreversion
Source: "{#ProjectRoot}\fonts\*"; DestDir: "{app}\fonts"; Flags: ignoreversion
Source: "{#ProjectRoot}\fonts\OFL.txt"; DestDir: "{app}\licences\noto-fonts"; Flags: ignoreversion
Source: "{#ProjectRoot}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
; Microsoft's own installer of the C++ runtime, run by the code below only where it is needed.
Source: "{#RuntimeInstaller}"; DestName: "vc_redist.x64.exe"; Flags: dontcopy

[Icons]
Name: "{autoprograms}\Denon Remote"; Filename: "{app}\denon-remote.exe"
Name: "{autodesktop}\Denon Remote"; Filename: "{app}\denon-remote.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\denon-remote.exe"; Description: "Start Denon Remote"; Flags: nowait postinstall skipifsilent

[Code]
// The program needs Microsoft's C++ runtime of the version it was built with, or a newer one; against an older one
// it crashes as it starts, without a word. So the setup looks at the runtime's libraries in the system folder and,
// where one is missing or older, runs Microsoft's installer silently.

var
  ARestartIsNeeded: Boolean;

// Microsoft's installer ends with 3010 or 1641 when the runtime is in use: Windows must restart.
function NeedRestart(): Boolean;
begin
  Result := ARestartIsNeeded;
end;

function TheVersionOf(const Name: String; var Major, Minor, Revision, Build: Cardinal): Boolean;
var
  High, Low: Cardinal;
begin
  Result := GetVersionNumbers(ExpandConstant('{sys}\') + Name, High, Low);
  if Result then
  begin
    Major := High shr 16;
    Minor := High and $FFFF;
    Revision := Low shr 16;
    Build := Low and $FFFF;
  end;
end;

function OlderThanNeeded(Major, Minor, Revision, Build: Cardinal): Boolean;
begin
  if Major <> {#RuntimeMajor} then
    Result := Major < {#RuntimeMajor}
  else if Minor <> {#RuntimeMinor} then
    Result := Minor < {#RuntimeMinor}
  else if Revision <> {#RuntimeRevision} then
    Result := Revision < {#RuntimeRevision}
  else
    Result := Build < {#RuntimeBuild};
end;

function MissingOrOlder(const Name: String): Boolean;
var
  Major, Minor, Revision, Build: Cardinal;
begin
  if not TheVersionOf(Name, Major, Minor, Revision, Build) then
    Result := True
  else
    Result := OlderThanNeeded(Major, Minor, Revision, Build);
end;

function TheRuntimeIsMissingOrOlder: Boolean;
begin
  Result := MissingOrOlder('msvcp140.dll') or MissingOrOlder('vcruntime140.dll')
            or MissingOrOlder('vcruntime140_1.dll');
end;

// "Start at login" (the program's own Run value) would name a removed program after uninstalling: it goes too.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    RegDeleteValue(HKEY_CURRENT_USER, 'Software\Microsoft\Windows\CurrentVersion\Run', 'Denon Remote');
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Installer: String;
  Ran: Boolean;
  ExitCode: Integer;
begin
  if CurStep <> ssPostInstall then
    exit;
  if not TheRuntimeIsMissingOrOlder then
  begin
    Log('The C++ runtime on this machine is {#RuntimeVersion} or newer: nothing to install.');
    exit;
  end;

  Log('The C++ runtime on this machine is missing or older than {#RuntimeVersion}: installing it.');
  WizardForm.StatusLabel.Caption := 'Installing Microsoft''s C++ runtime...';
  ExtractTemporaryFile('vc_redist.x64.exe');
  Installer := ExpandConstant('{tmp}\vc_redist.x64.exe');

  // The runtime belongs to the whole machine, so its installer needs an administrator.
  if IsAdmin then
    Ran := Exec(Installer, '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, ExitCode)
  else
    Ran := ShellExec('runas', Installer, '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, ExitCode);
  Log(Format('The C++ runtime installer ran: %d, with %d.', [Ord(Ran), ExitCode]));
  if Ran and ((ExitCode = 3010) or (ExitCode = 1641)) then
  begin
    ARestartIsNeeded := True;
    exit;
  end;

  // What counts is what the machine holds afterwards.
  if TheRuntimeIsMissingOrOlder then
  begin
    Log('The C++ runtime is still missing or older after its installer ran.');
    if not WizardSilent then
      MsgBox('Microsoft''s C++ runtime could not be installed, and Denon Remote needs it to start.' + #13#10#13#10
             + 'Install the "Microsoft Visual C++ Redistributable" (x64) from Microsoft, then start Denon Remote.',
             mbError, MB_OK);
  end;
end;
