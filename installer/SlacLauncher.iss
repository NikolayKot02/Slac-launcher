; Установщик Slac Launcher (Inno Setup 6 или 7).
;
; Ставится как Prism Launcher: для текущего пользователя, без прав администратора,
; в %LOCALAPPDATA%\Programs\Slac Launcher. Лаунчер хранит данные (сборки, миры, аккаунты)
; в папке data рядом с exe. Если выбрать установку для всех пользователей (Program Files),
; писать рядом с exe нельзя — тогда данные хранятся в %APPDATA%\Slac\Slac Launcher.
; При обновлении данные не трогаются, при удалении программы папка data тоже остаётся.
;
; Сборка вручную:
;   ISCC.exe /DAppVersion=1.0.0 /DSourceDir=<папка с exe и DLL> installer\SlacLauncher.iss
; Готовый файл: installer\Output\SlacLauncher-Setup-<версия>.exe

#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\dist\SlacLauncher"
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
; Без прав администратора: {autopf} = %LOCALAPPDATA%\Programs
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
DefaultDirName={autopf}\{#AppName}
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

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "ukrainian"; MessagesFile: "compiler:Languages\Ukrainian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; Всё из папки сборки: exe, DLL Qt и vcpkg, плагины Qt, переводы.
; vc_redist не нужен: DLL рантайма Visual C++ (msvcp140, vcruntime140...) уже лежат рядом с exe.
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "vc_redist*.exe"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
