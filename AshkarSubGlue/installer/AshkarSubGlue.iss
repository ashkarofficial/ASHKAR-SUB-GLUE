; ASHKAR SUB-GLUE - Commercial Windows x64 Installer (Inno Setup 6)
#ifndef PluginVersion
  #define PluginVersion "1.0.0"
#endif
#ifndef Vst3SourceDir
  #define Vst3SourceDir "..\\build\\AshkarSubGlue_artefacts\\Release\\VST3\\ASHKAR SUB-GLUE.vst3"
#endif
#ifdef AaxSourceDir
  #define HasAax DirExists(AaxSourceDir)
#else
  #define HasAax 0
#endif

[Setup]
AppId={{8B3A4E7C-9D12-4F5A-B630-003A584B5201}
AppName=ASHKAR SUB-GLUE
AppVersion={#PluginVersion}
AppVerName=ASHKAR SUB-GLUE v{#PluginVersion}
AppPublisher=ASHKAR Audio
AppPublisherURL=https://ashkaraudio.com
AppSupportURL=https://ashkaraudio.com/support
AppUpdatesURL=https://ashkaraudio.com
DefaultDirName={commoncf64}\VST3
DisableDirPage=no
DirExistsWarning=no
DisableReadyPage=no
AlwaysShowDirOnReadyPage=yes
AlwaysShowComponentsList=yes
DisableProgramGroupPage=yes
LicenseFile=LICENSE.txt
OutputDir=output
OutputBaseFilename=ASHKAR-SUB-GLUE-Windows-Setup-v{#PluginVersion}-x64
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
UninstallDisplayName=ASHKAR SUB-GLUE v{#PluginVersion}
CloseApplications=yes
RestartApplications=no

[Components]
Name: "vst3"; Description: "ASHKAR SUB-GLUE VST3 (64-bit)"; Types: full compact custom; Flags: fixed
#if HasAax
Name: "aax"; Description: "ASHKAR SUB-GLUE AAX Native (64-bit Pro Tools)"; Types: full
#endif

[InstallDelete]
Type: filesandordirs; Name: "{app}\ASHKAR SUB-GLUE.vst3"

[Files]
Source: "{#Vst3SourceDir}\\*"; DestDir: "{app}\ASHKAR SUB-GLUE.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
#if HasAax
Source: "{#AaxSourceDir}\\*"; DestDir: "{commoncf64}\Avid\Audio\Plug-Ins\ASHKAR SUB-GLUE.aaxplugin"; Components: aax; Flags: ignoreversion recursesubdirs createallsubdirs
#endif

[UninstallDelete]
Type: filesandordirs; Name: "{app}\ASHKAR SUB-GLUE.vst3"
#if HasAax
Type: filesandordirs; Name: "{commoncf64}\Avid\Audio\Plug-Ins\ASHKAR SUB-GLUE.aaxplugin"
#endif
