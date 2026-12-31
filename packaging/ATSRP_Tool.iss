[Setup]
AppName=ATSRP Tool
AppVersion=1.5.0
DefaultDirName={localappdata}\ATSRP_Tool
DefaultGroupName=ATSRP Tool
OutputDir=..\dist
OutputBaseFilename=ATSRP_Tool-1.5.0-win64-installer
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest

[Files]
Source: "..\dist\ATSRP_Tool\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{autoprograms}\ATSRP Tool"; Filename: "{app}\ATSRP_Tool.exe"
Name: "{autodesktop}\ATSRP Tool"; Filename: "{app}\ATSRP_Tool.exe"

[Run]
Filename: "{app}\ATSRP_Tool.exe"; Description: "启动 ATSRP Tool"; Flags: nowait postinstall skipifsilent
