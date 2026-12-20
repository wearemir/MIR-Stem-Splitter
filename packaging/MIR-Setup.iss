; EXODUS Stem Splitter - Windows x64 installer and offline in-place updater
#define AppName "EXODUS Stem Splitter"
#define AppVersion "0.3.0"
#define AppPublisher "EXODUS"

[Setup]
; Keep this AppId unchanged so future packages recognise and upgrade this install.
AppId={{82C07F25-8E87-4C22-ACCC-1708A8B72540}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\EXODUS\Stem Splitter
UsePreviousAppDir=yes
DisableDirPage=yes
DefaultGroupName={#AppName}
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
OutputDir=output
OutputBaseFilename=EXODUS-Stem-Splitter-Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
; If FL Studio has the VST3 loaded, ask for it to be closed before replacing files.
CloseApplications=yes
RestartApplications=no
UninstallDisplayName={#AppName}

[InstallDelete]
; Replace complete bundles so obsolete plugin or worker files cannot be left behind.
; The user's projects, source audio, and exported stems are outside these folders.
Type: filesandordirs; Name: "{commoncf}\VST3\MIR Stem Splitter.vst3"
Type: filesandordirs; Name: "{commoncf}\VST3\EXODUS Stem Splitter.vst3"
Type: filesandordirs; Name: "{app}\Worker"

[Files]
Source: "app\EXODUS Stem Splitter.vst3\*"; DestDir: "{commoncf}\VST3\EXODUS Stem Splitter.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "app\Worker\*"; DestDir: "{app}\Worker"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf}\VST3\MIR Stem Splitter.vst3"
Type: filesandordirs; Name: "{commoncf}\VST3\EXODUS Stem Splitter.vst3"
Type: filesandordirs; Name: "{app}\Worker"
