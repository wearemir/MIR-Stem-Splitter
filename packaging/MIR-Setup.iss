; MIR Stem Splitter - Windows x64 installer
#define AppName "MIR Stem Splitter"
#define AppVersion "0.2.0"
#define AppPublisher "MIR"

[Setup]
AppId={{82C07F25-8E87-4C22-ACCC-1708A8B72540}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\MIR\Stem Splitter
DefaultGroupName={#AppName}
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
OutputDir=output
OutputBaseFilename=MIR-Stem-Splitter-Setup
SetupIconFile=
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
UninstallDisplayName={#AppName}

[Dirs]
Name: "{commoncf}\VST3"; Permissions: users-modify

[Files]
Source: "app\MIR Stem Splitter.vst3\*"; DestDir: "{commoncf}\VST3\MIR Stem Splitter.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "app\Worker\*"; DestDir: "{app}\Worker"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf}\VST3\MIR Stem Splitter.vst3"
Type: filesandordirs; Name: "{app}\Worker"
