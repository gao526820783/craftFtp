; ============================================================
;  CraftFtp - Inno Setup 6 installer script
;  Output : ..\dist\CraftFtp_Setup.exe
;  Usage  : Open with Inno Setup IDE and Compile, or run:
;             "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" "%~dp0CraftFtp.iss"
;  Pre-req: run ..\build.bat first so craftFtp.exe and askpass.exe exist.
; ============================================================

#define MyAppName      "CraftFtp"
#define MyAppVersion   "1.0.0"
#define MyAppPublisher "CraftFtp"
#define MyAppExeName   "craftFtp.exe"

[Setup]
; Do not change AppId if you want upgrades to replace the old install.
AppId={{BDE84329-DF88-493E-BDDC-7198725FA0AB}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
OutputDir=..\dist
OutputBaseFilename=CraftFtp_Setup
SetupIconFile=..\app.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
; English wizard ships with Inno Setup - always available.
Name: "english"; MessagesFile: "compiler:Default.isl"
; Optional Simplified Chinese: drop ChineseSimplified.isl next to this script.
#ifexist "ChineseSimplified.isl"
Name: "chinesesimplified"; MessagesFile: "ChineseSimplified.isl"
#endif

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
; askpass.exe must sit next to craftFtp.exe (SFTP password auth via SSH_ASKPASS).
Source: "..\craftFtp.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\askpass.exe";  DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent
