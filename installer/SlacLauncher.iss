; Установщик Slac Launcher (Inno Setup 6 или 7).
;
; Ставится для текущего пользователя, без прав администратора, в %APPDATA%\Slac Launcher
; (AppData\Roaming). Лаунчер хранит данные (сборки, миры, аккаунты) в папке data рядом с exe —
; то есть тоже в AppData\Roaming\Slac Launcher\data.
; При обновлении данные не трогаются, при удалении программы папка data тоже остаётся.
;
; Версия берётся из src\updater.hpp (строка #define SLAC_VERSION "…") — как и у самого лаунчера.
;
; Сборка вручную:
;   ISCC.exe /DSourceDir=<папка с exe и DLL> installer\SlacLauncher.iss
; Готовый файл: installer\Output\SlacLauncher-Setup-<версия>.exe

; ---- версия из src\updater.hpp ----
#define VerHandle
#define VerLine
#define FileVersion ""
#sub ReadVersionLine
  #expr VerLine = FileRead(VerHandle)
  #if Pos('#define SLAC_VERSION "', VerLine) == 1
    #expr FileVersion = Copy(VerLine, 23, RPos('"', VerLine) - 23)
  #endif
#endsub
#for {VerHandle = FileOpen(AddBackslash(SourcePath) + "..\src\updater.hpp"); VerHandle && !FileEof(VerHandle); 0} ReadVersionLine
#if VerHandle
  #expr FileClose(VerHandle)
#endif

#ifndef AppVersion
  #if FileVersion == ""
    #error Не удалось прочитать версию из src\updater.hpp (строка #define SLAC_VERSION "...")
  #endif
  #define AppVersion FileVersion
#endif
#ifndef SourceDir
  #define SourceDir AddBackslash(SourcePath) + "..\dist\SlacLauncher"
#endif

#define AppName "Slac Launcher"
#define AppExe "SlacLauncher.exe"

#if !FileExists(AddBackslash(SourceDir) + AppExe)
  #error Нет готовой сборки в SourceDir. Сначала соберите лаунчер: powershell -ExecutionPolicy Bypass -File tools\make-installer.ps1
#endif

[Setup]
; Постоянный идентификатор программы — не менять, иначе обновления встанут второй копией
AppId={{6F3C1B52-8D4E-4A1F-9C7B-2E5A0D9B4C31}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Slac
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\{#AppExe}
SetupIconFile=..\resources\icon.ico
WizardStyle=modern
; Без прав администратора, в AppData\Roaming: {userappdata} = %APPDATA%
PrivilegesRequired=lowest
DefaultDirName={userappdata}\{#AppName}
; Всегда ставить в AppData\Roaming, даже если раньше лаунчер стоял в другой папке
UsePreviousAppDir=no
UsedUserAreasWarning=no
; Не спрашивать «Папка уже существует. Установить в неё?» — при обновлении это та же папка
DirExistsWarning=no
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2/max
SolidCompression=yes
OutputDir=Output
OutputBaseFilename=SlacLauncher-Setup-{#AppVersion}
; Закрыть запущенный лаунчер перед обновлением
CloseApplications=yes
RestartApplications=no

; Переводы установщика: стандартные сообщения Inno Setup + свои из папки translations
; (en.isl, ru.isl, uk.isl). Свой файл идёт вторым и заменяет стандартные тексты.
[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl,translations\ru.isl"
Name: "english"; MessagesFile: "compiler:Default.isl,translations\en.isl"
Name: "ukrainian"; MessagesFile: "compiler:Languages\Ukrainian.isl,translations\uk.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:Shortcuts}"

[Files]
; Всё из папки сборки: exe, DLL Qt и vcpkg, плагины Qt, переводы.
; vc_redist не нужен: DLL рантайма Visual C++ (msvcp140, vcruntime140...) уже лежат рядом с exe.
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "vc_redist*.exe"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchApp}"; Flags: nowait postinstall skipifsilent

[Code]
// Лаунчер уже установлен (в этой папке лежит SlacLauncher.exe) — это обновление:
// пропускаем приветствие, выбор папки, галочки и экран «Готово к установке» и сразу ставим.
// Галочки (ярлык на рабочем столе) берутся из прошлой установки.
function IsUpdate(): Boolean;
begin
  Result := FileExists(ExpandConstant('{userappdata}\{#AppName}\{#AppExe}'));
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := IsUpdate() and ((PageID = wpWelcome) or (PageID = wpSelectDir) or (PageID = wpSelectTasks) or (PageID = wpReady));
end;
