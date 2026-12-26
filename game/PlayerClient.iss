; Installer for players: the whole game and the launcher, which downloads every later change.
; Built by BuildPlayerClient.py, which passes Files, GameIni, Launcher, Icon and Output.
#define Name "Priston Server"
#define Site "https://pristontale.servegame.com"
#define Exe "PristonLauncher.exe"
#define LauncherDir "{localappdata}\Programs\Priston Launcher"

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
; Held by the launcher while it is open.
AppMutex=com.servegame.pristontale.launcher-sim
MinVersion=10.0
SetupIconFile={#Icon}
UninstallDisplayIcon={#LauncherDir}\{#Exe}
WizardStyle=modern
ShowLanguageDialog=auto
OutputDir={#Output}
OutputBaseFilename=PristonTale-Setup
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
en.WebView=Installing Microsoft WebView2...
pt.WebView=Instalando o Microsoft WebView2...
en.BadFolder=The game does not work in this folder. Choose one outside Program Files and Windows, with a short path and without accents.
pt.BadFolder=O jogo não funciona nesta pasta. Escolha uma fora de Arquivos de Programas e do Windows, com caminho curto e sem acentos.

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
Source: "{#Launcher}"; DestDir: "{#LauncherDir}"; DestName: "{#Exe}"; Flags: ignoreversion
; The launcher's window needs WebView2. Windows 11 and most Windows 10 computers already have it.
Source: "https://go.microsoft.com/fwlink/p/?LinkId=2124703"; DestDir: "{tmp}"; DestName: "WebView2Setup.exe"; ExternalSize: 1800000; Flags: external download ignoreversion deleteafterinstall; Check: NeedsWebView

[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{#LauncherDir}\{#Exe}"
Name: "{autodesktop}\{#Name}"; Filename: "{#LauncherDir}\{#Exe}"

[Registry]
; Game.exe opens the launcher from here when someone starts it directly.
Root: HKCU; Subkey: "Software\PristonLauncher"; ValueType: string; ValueName: "Path"; ValueData: "{#LauncherDir}\{#Exe}"; Flags: uninsdeletekey

[Run]
; Windows asks for permission here, only when the DirectX 9 library is missing.
Filename: "{app}\directx\redist\DXSETUP.exe"; Parameters: "/silent"; StatusMsg: "{cm:DirectX}"; Flags: shellexec waituntilterminated; Check: NeedsDirectX
Filename: "{tmp}\WebView2Setup.exe"; Parameters: "/silent /install"; StatusMsg: "{cm:WebView}"; Check: NeedsWebView
Filename: "{#LauncherDir}\{#Exe}"; Description: "{cm:LaunchProgram,{#Name}}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
; Also deletes the files that arrived with updates.
Filename: "{#LauncherDir}\{#Exe}"; Parameters: "--remove-game"; Flags: runhidden waituntilterminated; RunOnceId: "RemoveGame"

[UninstallDelete]
Type: files; Name: "{#LauncherDir}\PristonLauncher.old"
Type: filesandordirs; Name: "{localappdata}\PristonLauncher"
Type: filesandordirs; Name: "{localappdata}\com.servegame.pristontale.launcher"
Type: filesandordirs; Name: "{app}\.launcher"
; Screenshots stay.
Type: files; Name: "{app}\game.ini"
Type: files; Name: "{app}\Log*.txt"
Type: filesandordirs; Name: "{app}\save\data"
Type: filesandordirs; Name: "{app}\save\clanDATA"
Type: filesandordirs; Name: "{app}\save\logs"
Type: filesandordirs; Name: "{app}\save\crash"

[Code]
const
  WebView = 'Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';

function NeedsWebView: Boolean;
var
  Version: String;
begin
  Result := not ((RegQueryStringValue(HKLM32, 'SOFTWARE\' + WebView, 'pv', Version) or
                  RegQueryStringValue(HKCU, 'Software\' + WebView, 'pv', Version)) and (Version <> '') and (Version <> '0.0.0.0'));
end;

function Inside(Folder, Parent: String): Boolean;
begin
  Result := Pos(Lowercase(AddBackslash(ExpandConstant(Parent))), Lowercase(AddBackslash(Folder))) = 1;
end;

{ The same rules as game_folder in the launcher. }
function NextButtonClick(Page: Integer): Boolean;
var
  Folder: String;
  I: Integer;
begin
  Result := True;
  if Page <> wpSelectDir then
    Exit;
  Folder := WizardDirValue;
  Result := (Length(Folder) <= 100) and not (Inside(Folder, '{win}') or Inside(Folder, '{commonpf32}') or Inside(Folder, '{commonpf64}'));
  for I := 1 to Length(Folder) do
    if Ord(Folder[I]) > 127 then
      Result := False;
  if not Result then
    SuppressibleMsgBox(CustomMessage('BadFolder'), mbError, MB_OK, IDOK);
end;

{ Tells the launcher where the game is and which language to use. }
procedure CurStepChanged(Step: TSetupStep);
var
  Folder: String;
begin
  if Step <> ssPostInstall then
    Exit;
  Folder := ExpandConstant('{app}');
  StringChangeEx(Folder, '\', '\\', True);
  ForceDirectories(ExpandConstant('{localappdata}\PristonLauncher'));
  SaveStringToFile(ExpandConstant('{localappdata}\PristonLauncher\settings.json'),
    '{"folder": "' + Folder + '", "lang": "' + ActiveLanguage + '"}', False);
end;

function NeedsDirectX: Boolean;
begin
  Result := not FileExists(ExpandConstant('{syswow64}\d3dx9_43.dll'));
end;
