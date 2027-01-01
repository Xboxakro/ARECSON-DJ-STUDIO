#define MyAppName "ARECSON DJ STUDIO"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "ARECSON PROJECT"
#define MyAppExeName "arecson-dj.exe"

[Setup]
AppId={{8F7A3C21-9B5E-4D17-AE61-2D8F3A6C901B}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\ARECSON DJ STUDIO
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputDir=..\build\installer
OutputBaseFilename=ARECSON-DJ-STUDIO-Setup-{#MyAppVersion}-x64
ArchitecturesInstallIn64BitMode=x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\{#MyAppExeName}
PrivilegesRequired=admin
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Crear un acceso directo en el escritorio"; GroupDescription: "Accesos directos:"; Flags: unchecked

[Files]
Source: "..\build\Release\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\ARECSON DJ STUDIO"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\ARECSON DJ STUDIO"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Abrir ARECSON DJ STUDIO"; Flags: postinstall nowait skipifsilent
