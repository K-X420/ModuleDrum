; The Windows installer (Inno Setup 6): ModuleDrum and the Monomodule plugins, the standalone apps and the Library app.
;   iscc /DVersion=1.6.1 /DStage=<staged folder> /DOut=<output folder> packaging\windows\ModuleDrum.iss
; <staged folder> is what cmake/stage_release.cmake collects (VST3, Standalone, Library, LICENSE). Used by
; .github/workflows/build.yml. The plugins go where every host looks for them (Common Files\VST3), the Library app where
; the plugins look for it (Program Files\Shnolk\Monomodule).

#ifndef Version
  #error Pass /DVersion=x.y.z
#endif
#ifndef Stage
  #error Pass /DStage=<staged release folder>
#endif
#ifndef Out
  #define Out "."
#endif

[Setup]
AppId={{6B0F2C3E-7D1A-4B8E-9A55-3C2D4E1F0A6D}
AppName=ModuleDrum
AppVersion={#Version}
AppVerName=ModuleDrum {#Version}
AppPublisher=KX
AppPublisherURL=https://moduledrum.com
AppSupportURL=https://github.com/K-X420/ModuleDrum/issues
AppUpdatesURL=https://moduledrum.com
DefaultDirName={autopf}\ModuleDrum
DisableDirPage=yes
DefaultGroupName=ModuleDrum
DisableProgramGroupPage=yes
LicenseFile={#Stage}\LICENSE
OutputDir={#Out}
OutputBaseFilename=ModuleDrum-Windows-Setup
UninstallDisplayName=ModuleDrum {#Version}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Types]
Name: "full"; Description: "Everything"
Name: "drum"; Description: "ModuleDrum only"
Name: "custom"; Description: "Choose"; Flags: iscustom

[Components]
Name: "md"; Description: "ModuleDrum (VST3 plugin)"; Types: full drum custom; Flags: fixed
Name: "mdapp"; Description: "ModuleDrum standalone app"; Types: full drum custom
Name: "mnm"; Description: "Monomodule One, Six and FX (the Monomachine plugins)"; Types: full
Name: "mnmapp"; Description: "Monomodule One and Six standalone apps"; Types: full
Name: "lib"; Description: "Monomodule Library app (kits, patterns and sounds)"; Types: full drum

[InstallDelete]
; ModuleDrum was called "Monomodule MD" up to 1.3.0: the same plugin to a host
Type: filesandordirs; Name: "{commoncf64}\VST3\Monomodule MD.vst3"

[Files]
Source: "{#Stage}\VST3\ModuleDrum.vst3\*"; DestDir: "{commoncf64}\VST3\ModuleDrum.vst3"; Components: md; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\VST3\Monomodule One.vst3\*"; DestDir: "{commoncf64}\VST3\Monomodule One.vst3"; Components: mnm; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\VST3\Monomodule Six.vst3\*"; DestDir: "{commoncf64}\VST3\Monomodule Six.vst3"; Components: mnm; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\VST3\Monomodule FX.vst3\*"; DestDir: "{commoncf64}\VST3\Monomodule FX.vst3"; Components: mnm; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\Standalone\ModuleDrum.exe"; DestDir: "{app}"; Components: mdapp; Flags: ignoreversion
Source: "{#Stage}\Standalone\Monomodule One.exe"; DestDir: "{app}"; Components: mnmapp; Flags: ignoreversion
Source: "{#Stage}\Standalone\Monomodule Six.exe"; DestDir: "{app}"; Components: mnmapp; Flags: ignoreversion
Source: "{#Stage}\Library\Monomodule Library.exe"; DestDir: "{commonpf64}\Shnolk\Monomodule"; Components: lib; Flags: ignoreversion
Source: "{#Stage}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Stage}\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\ModuleDrum"; Filename: "{app}\ModuleDrum.exe"; Components: mdapp
Name: "{autoprograms}\Monomodule One"; Filename: "{app}\Monomodule One.exe"; Components: mnmapp
Name: "{autoprograms}\Monomodule Six"; Filename: "{app}\Monomodule Six.exe"; Components: mnmapp
Name: "{autoprograms}\Monomodule Library"; Filename: "{commonpf64}\Shnolk\Monomodule\Monomodule Library.exe"; Components: lib

[UninstallDelete]
Type: dirifempty; Name: "{commonpf64}\Shnolk\Monomodule"
Type: dirifempty; Name: "{commonpf64}\Shnolk"

[Messages]
FinishedLabel=ModuleDrum is installed. Open your DAW and rescan its plugins.%n%nThe first time it opens, ModuleDrum asks for the Machinedrum OS file (Elektron_SPS1-1UW_OS1.63.syx), a free download from elektron.se. Your kits, patterns and settings stay in your user folder, even if you uninstall.
