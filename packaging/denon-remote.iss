; --- Version ------------------------------------------------------------
; denon-remote.iss 1.0.35
; --- Version history ----------------------------------------------------
; v1.0.35: The setup's name uses hyphens: denon-remote-<version>-x64-setup.exe
; v0.0.30: Initial: the Windows setup of Denon Remote (Inno Setup 6), made by packaging\build_windows.ps1
;
; packaging\build_windows.ps1 passes Version (from pyproject.toml), Source (the program folder Nuitka made) and Icon
; (the .ico made from art\denon-remote.svg). The AppId never changes: Windows knows updates and the uninstaller by it.

#ifndef Version
  #error Version is not given: run packaging\build_windows.ps1
#endif
#ifndef Source
  #error Source is not given: run packaging\build_windows.ps1
#endif
#ifndef Icon
  #error Icon is not given: run packaging\build_windows.ps1
#endif

[Setup]
AppId={{004E18D7-0BA3-4108-8FEE-FFCA05667666}
AppName=Denon Remote
AppVersion={#Version}
AppVerName=Denon Remote {#Version}
AppPublisher=Rob Vandenberg
DefaultDirName={autopf}\Denon Remote
DefaultGroupName=Denon Remote
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputBaseFilename=denon-remote-{#Version}-x64-setup
SetupIconFile={#Icon}
UninstallDisplayIcon={app}\denon-remote.exe
UninstallDisplayName=Denon Remote
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
; For all users (asks for administrator rights); the person may choose to install for themselves only.
PrivilegesRequiredOverridesAllowed=dialog
; A running Denon Remote is closed before its files are replaced.
CloseApplications=yes

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#Source}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{autoprograms}\Denon Remote"; Filename: "{app}\denon-remote.exe"
Name: "{autodesktop}\Denon Remote"; Filename: "{app}\denon-remote.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\denon-remote.exe"; Description: "{cm:LaunchProgram,Denon Remote}"; Flags: nowait postinstall skipifsilent

[Code]
// "Start at login" (the app's own Run value) would point at a removed program after uninstalling: take it away too.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    RegDeleteValue(HKEY_CURRENT_USER, 'Software\Microsoft\Windows\CurrentVersion\Run', 'Denon Remote');
end;
