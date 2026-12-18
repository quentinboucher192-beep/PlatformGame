; Cosmic Platformer - Windows installer (Inno Setup 6)
;
; Build: installer\build_installer.ps1   (or: iscc /DStageDir=<staging folder> CosmicPlatformer.iss)
; The staging folder is produced by `cmake --install <build> --prefix <stage>` and contains
; CosmicPlatformer.exe, cosmic_tas.exe, the SDL3 DLLs, assets\, data\, docs\ and licenses\.
; cosmic_tas.exe: the search of the machine's runs, launched by the game as a child process for an
; administrator (ADMINISTRATION › TAS, docs/TAS.md); no secret in it, harmless for the players.
; cosmic-assets.exe (2.150): the command-line tool of the management site's assets (docs/online/API_KEYS.md),
; never launched by the game; it holds no key until an administrator gives it one (cosmic-assets login).
; The executable is linked against the static MSVC runtime: no redistributable needed.

#define MyAppName "Cosmic Platformer"
#define MyAppVersion "2.170.3"
#define MyAppPublisher "Cosmic Studio"
#define MyAppExeName "CosmicPlatformer.exe"
#ifndef StageDir
  #define StageDir "..\build\stage"
#endif

[Setup]
AppId={{8F3C2E71-5B1D-4C1A-9E3A-2C9D7B1F4E10}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputDir=Output
OutputBaseFilename=CosmicPlatformer-Setup-{#MyAppVersion}
SetupIconFile=app.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
ChangesAssociations=yes
MinVersion=10.0
; Saves live in the user's profile; the shortcut to them and the uninstall question
; intentionally refer to the installing user's folder.
UsedUserAreasWarning=no
; Language: chosen in the first window of the installer (preselected from the language of
; Windows). The installer is shown in that language, and the game starts in it: the choice
; is written to {app}\language.ini (see [INI]), read by the game at start when it is new;
; the game then keeps it in its settings (Settings > Game > "Langue / Language").
ShowLanguageDialog=yes
LanguageDetectionMethod=uilanguage

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"; LicenseFile: "license_fr.txt"
Name: "english"; MessagesFile: "compiler:Default.isl"; LicenseFile: "license_en.txt"

[CustomMessages]
french.TaskDesktop=Créer un raccourci sur le Bureau
english.TaskDesktop=Create a desktop shortcut
french.GroupShortcuts=Raccourcis :
english.GroupShortcuts=Shortcuts:
french.TaskAssoc=Ouvrir les packages de niveaux .cplanet avec Cosmic Platformer
english.TaskAssoc=Open .cplanet level packages with Cosmic Platformer
french.TaskLinks=Ouvrir les liens d'invitation aux projets (cosmic://) avec Cosmic Platformer
english.TaskLinks=Open project invitation links (cosmic://) with Cosmic Platformer
french.LinkType=Lien Cosmic Platformer
english.LinkType=Cosmic Platformer link
french.GroupFiles=Fichiers :
english.GroupFiles=Files:
french.LevelEditor=Éditeur de niveaux
english.LevelEditor=Level editor
french.EnemyEditor=Éditeur d'ennemis
english.EnemyEditor=Enemy editor
french.Docs=Documentation
english.Docs=Documentation
french.SavesFolder=Sauvegardes et créations
english.SavesFolder=Saves and creations
french.PackageType=Niveau Cosmic Platformer
english.PackageType=Cosmic Platformer level
french.DeleteSaves=Voulez-vous aussi supprimer vos sauvegardes, records, niveaux créés et packages importés ?
english.DeleteSaves=Do you also want to delete your saves, records, created levels and imported packages?
french.KeepSavesHint=Choisissez « Non » pour les conserver.
english.KeepSavesHint=Choose "No" to keep them.
french.LanguageNote=Langue du jeu : français (modifiable à tout moment dans Paramètres › Jeu › « Langue / Language »).
english.LanguageNote=Game language: English (can be changed at any time in Settings › Game › "Langue / Language").
; 2.142: the game still open (or not responding) while its files must be replaced (PrepareToInstall).
french.GameStillRunning=Cosmic Platformer est encore ouvert (ou ne répond plus) : ses fichiers ne peuvent pas être remplacés.%n%nVoulez-vous que l'installation ferme le jeu maintenant ? Une partie en cours non sauvegardée serait perdue.
english.GameStillRunning=Cosmic Platformer is still open (or not responding): its files cannot be replaced.%n%nDo you want Setup to close the game now? An unsaved game in progress would be lost.
french.GameCloseFirst=Fermez Cosmic Platformer (au besoin avec le Gestionnaire des tâches : Ctrl+Maj+Échap), puis relancez l'installation.
english.GameCloseFirst=Close Cosmic Platformer (with the Task Manager if needed: Ctrl+Shift+Esc), then run Setup again.
french.GameCannotClose=Impossible de fermer Cosmic Platformer. Fermez-le avec le Gestionnaire des tâches (Ctrl+Maj+Échap) ou redémarrez l'ordinateur, puis relancez l'installation.
english.GameCannotClose=Cosmic Platformer could not be closed. Close it with the Task Manager (Ctrl+Shift+Esc) or restart the computer, then run Setup again.

[Tasks]
Name: "desktopicon"; Description: "{cm:TaskDesktop}"; GroupDescription: "{cm:GroupShortcuts}"
Name: "association"; Description: "{cm:TaskAssoc}"; GroupDescription: "{cm:GroupFiles}"
Name: "links"; Description: "{cm:TaskLinks}"; GroupDescription: "{cm:GroupFiles}"

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Excludes: "cosmic_tas.exe,cosmic-assets.exe"; Flags: ignoreversion recursesubdirs createallsubdirs
; ADMINISTRATION › TAS: cosmic_tas.exe next to the game, named on its own line so that an installer
; built without it fails to compile (Inno Setup refuses a missing source file).
Source: "{#StageDir}\cosmic_tas.exe"; DestDir: "{app}"; Flags: ignoreversion
; 2.150: cosmic-assets.exe next to the game, on its own line for the same reason.
Source: "{#StageDir}\cosmic-assets.exe"; DestDir: "{app}"; Flags: ignoreversion

[INI]
; The language of the installation, for the game (Language=french or Language=english).
Filename: "{app}\language.ini"; Section: "Language"; Key: "Language"; String: "{language}"; Flags: uninsdeletesection

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\{cm:LevelEditor}"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--editor"
Name: "{group}\{cm:EnemyEditor}"; Filename: "{app}\{#MyAppExeName}"; Parameters: "--enemy-editor"
Name: "{group}\{cm:Docs}"; Filename: "{app}\docs\README.md"
Name: "{group}\{cm:SavesFolder}"; Filename: "{userappdata}\CosmicStudio\CosmicPlatformer"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\.cplanet"; ValueType: string; ValueName: ""; ValueData: "CosmicPlatformer.Package"; Flags: uninsdeletevalue; Tasks: association
Root: HKA; Subkey: "Software\Classes\CosmicPlatformer.Package"; ValueType: string; ValueName: ""; ValueData: "{cm:PackageType}"; Flags: uninsdeletekey; Tasks: association
Root: HKA; Subkey: "Software\Classes\CosmicPlatformer.Package\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#MyAppExeName},0"; Tasks: association
Root: HKA; Subkey: "Software\Classes\CosmicPlatformer.Package\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" --import ""%1"""; Tasks: association

; Invitation links: the game only puts the key in PROJETS → Rejoindre; joining is the player's choice.
Root: HKA; Subkey: "Software\Classes\cosmic"; ValueType: string; ValueName: ""; ValueData: "URL:{cm:LinkType}"; Flags: uninsdeletekey; Tasks: links
Root: HKA; Subkey: "Software\Classes\cosmic"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""; Tasks: links
Root: HKA; Subkey: "Software\Classes\cosmic\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#MyAppExeName},0"; Tasks: links
Root: HKA; Subkey: "Software\Classes\cosmic\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" ""%1"""; Tasks: links

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#MyAppName}}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; Only files the game may create inside its own folder (none by design). Saves live in
; %APPDATA%\CosmicStudio\CosmicPlatformer and are preserved unless the user asks.
Type: filesandordirs; Name: "{app}\user"
Type: files; Name: "{app}\language.ini"

[Code]
// "Ready to install" page: also says in which language the game will start.
function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo,
  MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := '';
  if MemoDirInfo <> '' then Result := Result + MemoDirInfo + NewLine + NewLine;
  if MemoGroupInfo <> '' then Result := Result + MemoGroupInfo + NewLine + NewLine;
  if MemoTasksInfo <> '' then Result := Result + MemoTasksInfo + NewLine + NewLine;
  Result := Result + CustomMessage('LanguageNote');
end;

// 2.142: « DeleteFile failed; code 5 » on CosmicPlatformer.exe: the game was still running when the
// files were copied (it closes itself after launching its installer, but may take a while, or hang).
// Before copying: wait for it (and cosmic_tas.exe, its TAS child process; 2.150: cosmic-assets.exe, the
// command-line tool, which an agent may be running) to end; if it does not, offer to close it (taskkill),
// and stop with a clear message rather than failing on a file.
const
  GameExe = '{#MyAppExeName}';
  TasExe = 'cosmic_tas.exe';
  AssetsExe = 'cosmic-assets.exe';

function ProcessCount(const ExeName: String): Integer;
var
  Locator, Service, Found: Variant;
begin
  Result := 0;
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    Service := Locator.ConnectServer('', 'root\CIMV2', '', '');
    Found := Service.ExecQuery('SELECT ProcessId FROM Win32_Process WHERE Name = ''' + ExeName + '''');
    Result := Found.Count;
  except
    Result := 0;
  end;
end;

function GameRunning(): Boolean;
begin
  Result := (ProcessCount(GameExe) > 0) or (ProcessCount(TasExe) > 0) or (ProcessCount(AssetsExe) > 0);
end;

function WaitGameClosed(TimeoutMs: Integer): Boolean;
var
  Waited: Integer;
begin
  Waited := 0;
  while GameRunning() and (Waited < TimeoutMs) do
  begin
    Sleep(250);
    Waited := Waited + 250;
  end;
  Result := not GameRunning();
end;

procedure CloseGame();
var
  ResultCode: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /T /IM ' + GameExe + ' /IM ' + TasExe + ' /IM ' + AssetsExe, '', SW_HIDE,
       ewWaitUntilTerminated, ResultCode);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := '';
  // The game closes itself after launching its installer: give it time to finish.
  if WaitGameClosed(15000) then
    exit;
  if not WizardSilent() then
  begin
    if MsgBox(CustomMessage('GameStillRunning'), mbConfirmation, MB_YESNO) <> IDYES then
    begin
      Result := CustomMessage('GameCloseFirst');
      exit;
    end;
  end;
  CloseGame();
  if not WaitGameClosed(10000) then
    Result := CustomMessage('GameCannotClose');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  SaveDir: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    SaveDir := ExpandConstant('{userappdata}\CosmicStudio\CosmicPlatformer');
    if DirExists(SaveDir) and not UninstallSilent then
    begin
      if MsgBox(CustomMessage('DeleteSaves') + #13#10 + '(' + SaveDir + ')' + #13#10#13#10 +
                CustomMessage('KeepSavesHint'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DelTree(SaveDir, True, True, True);
    end;
  end;
end;
