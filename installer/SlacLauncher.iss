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
AppId={{6F3C1B52-8D4E-4A1F-9C7B-2E5A0D9B4C31}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Slac
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\{#AppExe}
SetupIconFile=..\resources\icon.ico
WizardStyle=modern
PrivilegesRequired=lowest
DefaultDirName={userappdata}\{#AppName}
UsePreviousAppDir=no
UsedUserAreasWarning=no
DirExistsWarning=no
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2/max
SolidCompression=yes
OutputDir=Output
OutputBaseFilename=SlacLauncher-Setup-{#AppVersion}
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl,translations\ru.isl"
Name: "english"; MessagesFile: "compiler:Default.isl,translations\en.isl"
Name: "ukrainian"; MessagesFile: "compiler:Languages\Ukrainian.isl,translations\uk.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:Shortcuts}"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "vc_redist*.exe"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchApp}"; Flags: nowait postinstall skipifsilent

[Code]

function IsUpdate(): Boolean;
begin
  Result := FileExists(ExpandConstant('{userappdata}\{#AppName}\{#AppExe}'));
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := IsUpdate() and ((PageID = wpWelcome) or (PageID = wpSelectDir) or (PageID = wpSelectTasks) or (PageID = wpReady));
end;
