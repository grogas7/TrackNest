; Makes dist\TrackNest-Setup-<version>.exe from the release build, with Inno Setup 6.6 or later:
;
;     ISCC.exe installer\tracknest.iss
;
; docs\RELEASING.md has the whole procedure.

#define AppName "TrackNest"
#define AppUrl "https://github.com/grogas7/TrackNest"
#define BuildFolder AddBackslash(SourcePath) + "..\build\release\TrackNest_artefacts\"
#define AppExe BuildFolder + "Release\TrackNest.exe"

#ifnexist AppExe
  #error There is no release build yet. Run: cmake --build --preset release
#endif

; What the app says about itself, so that all of it is written down in CMakeLists.txt only.
; The publisher is a placeholder until there is a certificate to sign with.
#define AppVersion GetStringFileInfo(AppExe, "ProductVersion")
#define AppPublisher GetStringFileInfo(AppExe, "CompanyName")
#define AppCopyright GetStringFileInfo(AppExe, "LegalCopyright")

[Setup]
; What Windows knows the app by. With another one, an update would install a second copy.
AppId={{79EB7626-0BEA-4B58-BBE2-376985EB6944}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
AppCopyright={#AppCopyright}
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
VersionInfoVersion={#AppVersion}

; The app is 64-bit, and needs the Windows that JUCE needs.
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0

; For everyone on the computer, in Program Files. With /CURRENTUSER on the command line it goes
; to the user's own folder instead, which needs no administrator.
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
DefaultDirName={autopf}\{#AppName}
DisableProgramGroupPage=yes

; JUCE holds this lock while the app runs. Neither setup nor uninstall can replace it then.
AppMutex=Global\juceAppLock_{#AppName}

; Shown but not to be agreed to: the licence says that using the app does not need that.
InfoBeforeFile=..\LICENSE

SetupIconFile={#BuildFolder}JuceLibraryCode\icon.ico
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\TrackNest.exe
WizardStyle=modern dynamic
ChangesAssociations=yes

Compression=lzma2
SolidCompression=yes
OutputDir=..\dist
OutputBaseFilename={#AppName}-Setup-{#AppVersion}

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "projectfiles"; Description: "{cm:AssocFileExtension,{#AppName},.tracktionedit}"

[Files]
; The C++ runtime is inside the .exe, so there are no DLLs.
Source: "{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\THIRD-PARTY-NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\TrackNest.exe"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\TrackNest.exe"; Tasks: desktopicon

[Registry]
; Tracktion's own programs use this kind of file too. This adds TrackNest to what can open it,
; and does not take it away from them.
Root: HKA; Subkey: "Software\Classes\.tracktionedit"; Flags: uninsdeletekeyifempty; Tasks: projectfiles
Root: HKA; Subkey: "Software\Classes\.tracktionedit\OpenWithProgids"; ValueType: string; ValueName: "TrackNest.Project"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: projectfiles
Root: HKA; Subkey: "Software\Classes\TrackNest.Project"; ValueType: string; ValueName: ""; ValueData: "TrackNest project"; Flags: uninsdeletekey; Tasks: projectfiles
Root: HKA; Subkey: "Software\Classes\TrackNest.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\TrackNest.exe,0"; Tasks: projectfiles
Root: HKA; Subkey: "Software\Classes\TrackNest.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\TrackNest.exe"" ""%1"""; Tasks: projectfiles

[Run]
Filename: "{app}\TrackNest.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

; Settings, recordings and the log are the user's, in %APPDATA%\TrackNest. They stay when the
; app is uninstalled.
