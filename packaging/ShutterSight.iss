; Inno Setup script for the ShutterSight Windows installer.
;
; Build it with packaging/make-installer.ps1, or directly:
;   iscc packaging/ShutterSight.iss /DStagingDir=<dir with the deployed app>
;
; The staging directory is what windeployqt produced: ShutterSight.exe plus
; every Qt DLL, plugin and translation it needs, so the installed app has no
; dependency on a Qt SDK being present.

#define MyAppName "ShutterSight"
#ifndef MyAppVersion
  #define MyAppVersion "2.0.3"
#endif
#define MyAppPublisher "Makerxm800"
#define MyAppURL "https://github.com/Makerxm800/shuttersight"
#define MyAppExeName "ShutterSight.exe"
#ifndef StagingDir
  #define StagingDir "..\dist\stage"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif

[Setup]
; A stable ID: changing it would install a second copy next to an old one.
AppId={{7C4A1F62-3D5B-4C7E-9E1A-5B2C6D8F0A11}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}/issues
AppUpdatesURL={#MyAppURL}/releases
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename=ShutterSight-Setup-{#MyAppVersion}-x64
SetupIconFile=..\assets\shuttersight.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName}
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; The Visual C++ runtime is a machine-wide dependency when installing for
; everyone; "dialog" also lets people without admin rights install just for
; themselves (setup then offers "all users" / "just for me").
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
ChangesAssociations=yes
MinVersion=10.0.17763

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; \
    GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "associate"; Description: "Let ShutterSight appear in the Open with menu for images"; \
    GroupDescription: "Image files:"

[Files]
; The whole deployed app: exe, Qt DLLs, image/format plugins, styles, and
; the Microsoft Visual C++ runtime DLLs. Windows loads DLLs from the
; application folder first, so the installed app starts even on a machine
; that has no VC++ redist and no Qt SDK - the "VCRUNTIME140.dll was not
; found" / "Qt6Network.dll was not found" crashes.
Source: "{#StagingDir}\*"; DestDir: "{app}"; \
    Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; \
    Tasks: desktopicon

[Registry]
; Register a ProgID so ShutterSight shows up in "Open with" for the image
; types it can display. Windows keeps the user's own default choice intact
; (defaults are only ever set by the user through the Settings app).
; HKA = HKLM for an all-users install, HKCU for a per-user one, so this
; works without admin rights too.
Root: HKA; Subkey: "Software\Classes\ShutterSight.Image"; \
    ValueType: string; ValueData: "ShutterSight image"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\ShutterSight.Image\DefaultIcon"; \
    ValueType: string; ValueData: "{app}\{#MyAppExeName},0"
Root: HKA; Subkey: "Software\Classes\ShutterSight.Image\shell\open\command"; \
    ValueType: string; ValueData: """{app}\{#MyAppExeName}"" ""%1"""
Root: HKA; Subkey: "Software\Classes\.avif\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.bmp\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.gif\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.ico\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.jfif\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.jpeg\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.jpg\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.jpe\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.png\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.svg\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.tif\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.tiff\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')
Root: HKA; Subkey: "Software\Classes\.webp\OpenWithProgids"; \
    ValueType: string; ValueName: "ShutterSight.Image"; ValueData: ""; \
    Flags: uninsdeletevalue; Check: TaskIsChecked('associate')

[Run]
Filename: "{app}\{#MyAppExeName}"; \
    Description: "{cm:LaunchProgram,{#MyAppName}}"; \
    Flags: nowait postinstall skipifsilent

[UninstallDelete]
; ShutterSight keeps its settings in the user's registry hive, not here, so
; nothing of the app is left behind in {app} beyond these files.
Type: filesandordirs; Name: "{app}"

[Code]
{ TaskIsChecked('associate') guards the Open-with registration entries so
  they are only written (and later cleaned up) when the task is selected. }
function TaskIsChecked(TaskName: String): Boolean;
begin
  Result := WizardIsTaskSelected(TaskName);
end;
