; ============================================================================
; Prateek oneclick VOCALDNA v1.5.0 — All-in-One Windows x64 Setup Wizard
; Bundles: 64-bit VST3 Plug-in + Standalone App + Official Offline User Guide
; Produces: dist\Prateek_oneclick_VOCALDNA_1.5.0_Windows_Setup.exe
; ============================================================================

#define AppName      "Prateek oneclick VOCALDNA"
#define AppVersion   "1.5.0"
#define AppPublisher "Prateek Audio"
#define AppExeName   "Prateek oneclick VOCALDNA.exe"
#define GuideName    "Prateek oneclick VOCALDNA User Guide.html"

#ifndef BuildDir
  #define BuildDir "..\..\build-win"
#endif

#define ArtefactsDir BuildDir + "\PrateekVocalAlchemy_artefacts\Release"

[Setup]
AppId={{A73D9E41-52B8-4E19-9D44-000056444E41}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\{#AppPublisher}\{#AppName}
DefaultGroupName={#AppPublisher}\{#AppName}
LicenseFile=..\license.txt
OutputDir=..\..\dist
OutputBaseFilename=Prateek_oneclick_VOCALDNA_{#AppVersion}_Windows_Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DisableProgramGroupPage=yes
UninstallDisplayName={#AppName} ({#AppVersion})

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Full Installation (VST3 Plug-in + Standalone App + User Guide)"
Name: "vst3only"; Description: "VST3 Plug-in + User Guide"
Name: "custom"; Description: "Custom Installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 Plug-in (64-bit — FL Studio, Ableton Live, Cubase, Studio One, REAPER)"; Types: full vst3only custom
Name: "standalone"; Description: "Standalone Application (64-bit .exe)"; Types: full custom
Name: "guide"; Description: "Official User Guide & Producer Manual (Offline HTML)"; Types: full vst3only custom

[Tasks]
Name: "desktopicon"; Description: "Create a &Desktop shortcut for the Standalone App"; GroupDescription: "Additional shortcuts:"; Components: standalone; Flags: unchecked

[Files]
Source: "{#ArtefactsDir}\VST3\Prateek oneclick VOCALDNA.vst3\*"; DestDir: "{code:GetVst3Dir}\Prateek oneclick VOCALDNA.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ArtefactsDir}\Standalone\{#AppExeName}"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "..\..\docs\Prateek_oneclick_VOCALDNA_User_Guide.html"; DestDir: "{app}"; DestName: "{#GuideName}"; Components: guide; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExeName}"; Components: standalone
Name: "{group}\{#AppName} User Guide"; Filename: "{app}\{#GuideName}"; Components: guide
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExeName}"; Components: standalone; Tasks: desktopicon

[Run]
Filename: "{app}\{#GuideName}"; Description: "Open {#AppName} Official User Guide"; Components: guide; Flags: shellexec nowait postinstall skipifsilent
Filename: "{app}\{#AppExeName}"; Description: "Launch {#AppName} Standalone"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked

[Code]
function GetVst3Dir(Param: String): String;
begin
  if IsAdminInstallMode then
    Result := ExpandConstant('{commoncf64}\VST3')
  else
    Result := ExpandConstant('{localappdata}\Programs\Common\VST3');
end;
