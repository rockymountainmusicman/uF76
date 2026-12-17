; Inno Setup script, built by the CI workflow (see .github/workflows/build.yml)
[Setup]
AppId={{63D058A0-40C2-4DDE-A325-A1237142C3E1}
AppName=uF76
AppVersion=0.1.0
AppPublisher=uF76 Audio
DefaultDirName={autopf}\uF76
DisableProgramGroupPage=yes
SourceDir=..
OutputDir=installer\Output
OutputBaseFilename=uF76-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone application"; Types: full

[Files]
Source: "dist\VST3\uF76.vst3\*"; DestDir: "{commoncf64}\VST3\uF76.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion; Components: vst3
Source: "dist\Standalone\uF76.exe"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Components: standalone

[Icons]
Name: "{autoprograms}\uF76"; Filename: "{app}\uF76.exe"; Components: standalone
