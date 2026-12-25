; -----------------------------------------------------------------------------------------
;   author          : Kutay Coskuner
;   ai-contributors : Claude Opus 5.6 (claude-opus-5-6)
;   last update     : 2026-12-25
;   disclaimer      : Provided as is, without warranty of any kind; use at your own risk.
;                     Check outputs before relying on them.
; -----------------------------------------------------------------------------------------
; obs-input-overlay.iss -- Inno Setup script for the Windows installer
; (obs-input-overlay-<version>-win-x64-setup.exe).
;
; Packs the folder that `tasks.py --installer` makes and, on the user's PC:
;   - reads the installed OBS's version: 33 and newer want the DLL directly in the addon's
;     folder, 31 and 32 in bin\64bit (the same rule as scripts/install_addon.py)
;   - copies the addon to C:\ProgramData\obs-studio\plugins\obs-input-overlay, where every OBS
;     looks, and replaces an earlier version there; the settings made in OBS stay
;   - adds an uninstaller
;
; Requires: Inno Setup 6.3+ (ISCC.exe). Run it through scripts/tasks.py --installer, which
; passes the values below with /D; the version comes from addon/CMakeLists.txt that way.
;   AppVersion  e.g. 0.11.0
;   PackageDir  dist\obs-input-overlay-<version>-win-x64-portable\obs-input-overlay
;   OutputDir   where the setup exe goes (dist\)
;   OutputName  the setup's file name without .exe
;
; Gotcha: AppId must never change -- Windows uses it to find the installed version for
; updates and uninstall. Paths below are relative to this file ({#SourcePath}).

#define AppName "OBS Input Overlay"
#define AppUrl "https://github.com/kutaycoskuner/obs-input-overlay"
#define Dll "obs-input-overlay.dll"

#ifndef AppVersion
  #error AppVersion is missing; build the installer with: python scripts/tasks.py --installer
#endif
#ifndef PackageDir
  #error PackageDir is missing; build the installer with: python scripts/tasks.py --installer
#endif
#ifndef OutputDir
  #define OutputDir SourcePath + "..\..\dist"
#endif
#ifndef OutputName
  #define OutputName "obs-input-overlay-" + AppVersion + "-win-x64-setup"
#endif

[Setup]
AppId={{B0C1E0C5-6B0E-4B57-9D0B-5A3C8E3E7A41}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Kutay Coskuner
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
VersionInfoVersion={#AppVersion}
; the one folder OBS looks in, so there is nothing to choose
DefaultDirName={commonappdata}\obs-studio\plugins\obs-input-overlay
DisableDirPage=yes
DisableProgramGroupPage=yes
DirExistsWarning=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; a running OBS holds the DLL: the setup asks to close it, and never does so by itself
CloseApplications=yes
RestartApplications=no
LicenseFile={#SourcePath}..\..\LICENSE
UninstallDisplayName={#AppName}
OutputDir={#OutputDir}
OutputBaseFilename={#OutputName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

[InstallDelete]
; the other layout's DLL, or OBS would find two; and page files an earlier version had
Type: files; Name: "{app}\bin\64bit\{#Dll}"; Check: NewLayout
Type: files; Name: "{app}\{#Dll}"; Check: not NewLayout
Type: filesandordirs; Name: "{app}\data\page"

[Files]
Source: "{#PackageDir}\{#Dll}"; DestDir: "{app}"; Flags: ignoreversion; Check: NewLayout
Source: "{#PackageDir}\{#Dll}"; DestDir: "{app}\bin\64bit"; Flags: ignoreversion; Check: not NewLayout
Source: "{#PackageDir}\data\*"; DestDir: "{app}\data"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
FinishedLabelNoIcons=[name] is installed.%n%nStart OBS and add the source "Keyboard && Mouse Overlay".
FinishedLabel=[name] is installed.%n%nStart OBS and add the source "Keyboard && Mouse Overlay".

[Code]
const
  FirstVersion = 31;    // the headers the addon is built with
  FirstNewVersion = 33; // the first OBS with the new folder layout

var
  ObsVersion: Integer; // the first number; 0: not found

function ReadObsVersion: Integer;
var
  Folder: String;
  High, Low: Cardinal;
begin
  Result := 0;
  if not RegQueryStringValue(HKLM64, 'SOFTWARE\OBS Studio', '', Folder) then
    if not RegQueryStringValue(HKLM32, 'SOFTWARE\OBS Studio', '', Folder) then
      exit;
  if GetVersionNumbers(AddBackslash(Folder) + 'bin\64bit\obs64.exe', High, Low) then
    Result := High shr 16;
end;

function NewLayout: Boolean;
begin
  Result := (ObsVersion = 0) or (ObsVersion >= FirstNewVersion);
end;

function InitializeSetup: Boolean;
begin
  ObsVersion := ReadObsVersion;
  Result := True;
  if ObsVersion = 0 then
    Result := SuppressibleMsgBox('OBS was not found on this PC (the Steam version can''t be detected).' + #13#10#13#10 +
      'Install for OBS 33 or newer?', mbConfirmation, MB_YESNO, IDYES) = IDYES
  else if ObsVersion < FirstVersion then
  begin
    SuppressibleMsgBox('This addon needs OBS 31.1 or newer; OBS ' + IntToStr(ObsVersion) + ' is installed. Update OBS first.',
      mbError, MB_OK, IDOK);
    Result := False;
  end;
end;
