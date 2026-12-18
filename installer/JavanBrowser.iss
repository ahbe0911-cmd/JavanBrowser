#define MyAppName "Javan Browser"
#define MyAppVersion "2.0.0"
#define MyAppPublisher "Javan Cafinet"
#define MyAppExeName "JavanBrowser.exe"

[Setup]
AppId={{8F4C2A91-6B3E-4D72-9A15-3E7C90F4B218}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\JavanBrowser
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\release
OutputBaseFilename=JavanBrowser-Setup-v{#MyAppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
UsePreviousAppDir=yes
UsePreviousTasks=yes
VersionInfoVersion={#MyAppVersion}.0
AppPublisherURL=https://github.com/ahbe0911-cmd/JavanBrowser
AppUpdatesURL=https://github.com/ahbe0911-cmd/JavanBrowser/releases/latest
AppSupportURL=https://github.com/ahbe0911-cmd/JavanBrowser/issues
PrivilegesRequired=admin
UninstallDisplayIcon={app}\{#MyAppExeName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[InstallDelete]
Type: files; Name: "{app}\portable.flag"
Type: filesandordirs; Name: "{app}\ui\sidebar"

[Files]
Source: "..\dist\JavanBrowser\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

Name: "{group}\Check for updates"; Filename: "https://github.com/ahbe0911-cmd/JavanBrowser/releases/latest"

[Run]
Filename: "{sys}\icacls.exe"; Parameters: """{app}"" /grant *S-1-15-2-2:(OI)(CI)(RX)"; Flags: runhidden waituntilterminated
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
