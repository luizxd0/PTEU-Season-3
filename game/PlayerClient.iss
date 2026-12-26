; Installer for players. Built by BuildPlayerClient.py, which passes Files, GameIni, Icon and Output.
#define Name "Priston Server"
#define Site "https://pristontale.servegame.com"

[Setup]
AppId={{6E3C1B52-93D4-4C0B-9B7E-2D5A6F1C8E47}
AppName={#Name}
AppVersion={#Version}
AppVerName={#Name}
AppPublisher={#Name}
AppPublisherURL={#Site}
; Not Program Files: the game writes its settings, logs and screenshots in its own folder.
DefaultDirName={sd}\Games\{#Name}
PrivilegesRequired=lowest
DisableProgramGroupPage=yes
DisableDirPage=no
MinVersion=10.0
SetupIconFile={#Icon}
UninstallDisplayIcon={app}\Game.exe
WizardStyle=modern
ShowLanguageDialog=auto
OutputDir={#Output}
OutputBaseFilename=PristonServer-Setup
Compression=lzma2/normal
SolidCompression=yes
LZMAUseSeparateProcess=yes
LZMANumBlockThreads=8

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "pt"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[CustomMessages]
en.DirectX=Installing DirectX...
pt.DirectX=Instalando o DirectX...

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"

[Dirs]
Name: "{app}\save\data"
Name: "{app}\save\clanDATA"
Name: "{app}\save\logs"
Name: "{app}\save\crash"
Name: "{app}\save\screenshots"

[Files]
; An update keeps the player's own settings.
Source: "{#GameIni}"; DestDir: "{app}"; DestName: "game.ini"; Flags: onlyifdoesntexist
#include Files

[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\Game.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\{#Name}"; Filename: "{app}\Game.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
; Windows asks for permission here, only when the DirectX 9 library is missing.
Filename: "{app}\directx\redist\DXSETUP.exe"; Parameters: "/silent"; StatusMsg: "{cm:DirectX}"; Flags: shellexec waituntilterminated; Check: NeedsDirectX
Filename: "{app}\Game.exe"; WorkingDir: "{app}"; Description: "{cm:LaunchProgram,{#Name}}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; Screenshots stay.
Type: files; Name: "{app}\game.ini"
Type: files; Name: "{app}\Log*.txt"
Type: filesandordirs; Name: "{app}\save\data"
Type: filesandordirs; Name: "{app}\save\clanDATA"
Type: filesandordirs; Name: "{app}\save\logs"
Type: filesandordirs; Name: "{app}\save\crash"

[Code]
function NeedsDirectX: Boolean;
begin
  Result := not FileExists(ExpandConstant('{syswow64}\d3dx9_43.dll'));
end;
