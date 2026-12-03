#define Version GetEnv("B3_VERSION")
#define Out "..\build\ClassicB3_artefacts\Release"
[Setup]
AppId={{8D1E6B34-9A57-4C02-B7E5-3F6A21C9D480}
AppName=Classic B3
AppVersion={#Version}
AppPublisher=Classic Keys
DefaultDirName={autopf}\Classic B3
DefaultGroupName=Classic B3
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\dist
OutputBaseFilename=Classic-B3-{#Version}-Windows-Instalador
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\Classic B3.exe

[Languages]
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Tasks]
Name: "desktopicon"; Description: "Criar atalho na área de trabalho"

[Files]
Source: "{#Out}\Standalone\Classic B3.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Out}\VST3\Classic B3.vst3\*"; DestDir: "{commoncf64}\VST3\Classic B3.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Classic B3"; Filename: "{app}\Classic B3.exe"
Name: "{autodesktop}\Classic B3"; Filename: "{app}\Classic B3.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Classic B3.exe"; Description: "Abrir o Classic B3"; Flags: nowait postinstall skipifsilent
