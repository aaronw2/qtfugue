; QtFugue - TinyFugue's engine with a Qt user interface
; SPDX-License-Identifier: GPL-3.0-or-later
;
; The Windows setup program, made with Inno Setup 6.3 or later by
; "build.ps1 -Installer", which gives AppVersion, Source (the folder that
; -Deploy makes) and Output.  It asks whether to install for this user alone or
; for everyone; /CURRENTUSER and /ALLUSERS say so without asking, and /SILENT
; asks nothing.
;
; Settings aren't its business: %APPDATA%\QtFugue and .tfrc are never
; touched, and neither is what someone adds to the program's folder
; (tf-lib\local.tf, dictionaries), as setup and uninstall only know their own
; files.

[Setup]
AppId={{6E0B4B0B-6B53-4B0E-9C55-7D1C0B8F5A3E}
AppName=QtFugue
AppVersion={#AppVersion}
AppVerName=QtFugue {#AppVersion}
AppPublisher=Aaron Williams
AppPublisherURL=https://github.com/aaronw2/qtfugue
AppSupportURL=https://github.com/aaronw2/qtfugue/issues
AppUpdatesURL=https://github.com/aaronw2/qtfugue/releases
VersionInfoVersion={#AppVersion}
; Program Files, or %LOCALAPPDATA%\Programs for one user
DefaultDirName={autopf}\QtFugue
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Windows 10 1809: what Qt 6.8 needs
MinVersion=10.0.17763
OutputDir={#Output}
OutputBaseFilename=QtFugue-setup
SetupIconFile=..\desktop\qtfugue.ico
UninstallDisplayIcon={app}\qtfugue.ico
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Tasks]
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
; never someone's own local.tf, if the source folder was used
Source: "{#Source}\*"; DestDir: "{app}"; Excludes: "\tf-lib\local.tf"; Flags: ignoreversion recursesubdirs
Source: "..\desktop\qtfugue.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\QtFugue"; Filename: "{app}\qtfugue.exe"; IconFilename: "{app}\qtfugue.ico"
Name: "{autodesktop}\QtFugue"; Filename: "{app}\qtfugue.exe"; IconFilename: "{app}\qtfugue.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\qtfugue.exe"; Description: "{cm:LaunchProgram,QtFugue}"; Flags: nowait postinstall skipifsilent
