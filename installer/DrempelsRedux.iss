; SPDX-License-Identifier: GPL-3.0-only
; Drempels Redux v2.0.1 installer, copyright (c) 2026 MorpheusUK.
#ifndef AppVersion
  #define AppVersion "2.0.1"
#endif
#ifndef PackageDir
  #define PackageDir "..\out\DrempelsRedux"
#endif
#ifndef InstallerOutputDir
  #define InstallerOutputDir "..\build\installer"
#endif

[Setup]
AppId={{2EB81DDD-2026-4D64-AD29-6824D2892493}
AppName=Drempels Redux
AppVersion={#AppVersion}
AppVerName=Drempels Redux v{#AppVersion}
AppPublisher=MorpheusUK
AppCopyright=© 2026 MorpheusUK. All rights reserved, subject to GNU GPL v3.0. Original Drempels © 2000–2005 Ryan M. Geiss.
VersionInfoVersion={#AppVersion}.0
DefaultDirName={autopf}\Drempels Redux
DefaultGroupName=Drempels Redux
AllowNoIcons=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
UsePreviousPrivileges=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
WizardStyle=modern dynamic
SetupIconFile=..\resources\drempels.ico
UninstallDisplayIcon={app}\DrempelsRedux.exe
LicenseFile=..\COPYING
InfoBeforeFile=..\LICENSE.md
OutputDir={#InstallerOutputDir}
OutputBaseFilename=DrempelsRedux-{#AppVersion}-Setup-x64
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
RestartApplications=no
UninstallDisplayName=Drempels Redux

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked
Name: "screensaver"; Description: "Register the screensaver with Windows (requires all-users installation)"; GroupDescription: "Windows integration:"; Flags: unchecked

[Files]
Source: "{#PackageDir}\DrempelsRedux.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PackageDir}\DrempelsRedux.scr"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PackageDir}\DrempelsRedux.scr"; DestDir: "{sys}"; Flags: ignoreversion 64bit; Tasks: screensaver; Check: IsAdminInstallMode
Source: "{#PackageDir}\COPYING"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PackageDir}\LICENSE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PackageDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PackageDir}\docs\*.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "{#PackageDir}\textures\*.jpg"; DestDir: "{app}\textures"; Flags: ignoreversion
Source: "{#PackageDir}\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion

[Registry]
Root: HKLM; Subkey: "Software\MorpheusUK\DrempelsRedux"; ValueType: string; ValueName: "InstallDir"; ValueData: "{app}"; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: screensaver; Check: IsAdminInstallMode

[Icons]
Name: "{group}\Drempels Redux"; Filename: "{app}\DrempelsRedux.exe"
Name: "{group}\Drempels Redux settings"; Filename: "{app}\DrempelsRedux.exe"; Parameters: "/c"
Name: "{group}\Drempels Redux screensaver"; Filename: "{app}\DrempelsRedux.scr"; Parameters: "/s"
Name: "{group}\Licence"; Filename: "{app}\COPYING"
Name: "{autodesktop}\Drempels Redux"; Filename: "{app}\DrempelsRedux.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\DrempelsRedux.exe"; Description: "Launch Drempels Redux"; Flags: nowait postinstall skipifsilent unchecked

[Code]
function ScreenSaverScopeError: String;
begin
  Result := '';
  if WizardIsTaskSelected('screensaver') and not IsAdminInstallMode then
    Result := 'Windows screensaver registration requires an all-users installation.' + #13#10 + #13#10 +
      'Cancel Setup and run it again, then choose Install for all users at the installation-mode prompt. ' +
      'Alternatively, clear the screensaver checkbox to continue with a per-user installation.';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  ErrorText: String;
begin
  Result := True;
  if CurPageID = wpSelectTasks then begin
    ErrorText := ScreenSaverScopeError;
    if ErrorText <> '' then begin
      MsgBox(ErrorText, mbInformation, MB_OK);
      Result := False;
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  { Also guard silent installs: never silently skip a requested registration. }
  Result := ScreenSaverScopeError;
end;


