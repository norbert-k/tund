; Builds TunD-Setup.exe with Inno Setup from the finished app in the TunD folder:
;   iscc /DVersion=3.2 tools\windows\tund.iss

[Setup]
AppId={{6C9B1C1E-58C4-4B0E-9C0D-7A3F0D2E51A7}
AppName=TunD
AppVersion={#Version}
AppVerName=TunD {#Version}
AppPublisher=norbert-k
AppPublisherURL=https://github.com/norbert-k/tund
; The same folder that "tund-cli install" uses for the background service.
DefaultDirName={autopf}\TunD
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
UsedUserAreasWarning=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
SetupIconFile=..\..\gui\windows\runner\resources\app_icon.ico
UninstallDisplayIcon={app}\TunD.exe
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
CloseApplications=no
OutputDir=..\..
OutputBaseFilename=TunD-Setup

[Files]
Source: "..\..\TunD\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{autoprograms}\TunD"; Filename: "{app}\TunD.exe"

[Registry]
; Written by the app itself (lib/desktop/autostart.dart), removed together with it.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueName: "TunD"; ValueType: none; Flags: uninsdeletevalue

[Run]
Filename: "{app}\tund-cli.exe"; Parameters: "install"; StatusMsg: "Starting the TunD service..."; Flags: runhidden
Filename: "{app}\TunD.exe"; Parameters: "--first-run"; Description: "Open TunD"; Flags: postinstall nowait skipifsilent

[UninstallRun]
Filename: "{sys}\taskkill.exe"; Parameters: "/f /im TunD.exe"; RunOnceId: "App"; Flags: runhidden
Filename: "{app}\tund-cli.exe"; Parameters: "uninstall"; RunOnceId: "Service"; Flags: runhidden

[Code]
{ Files of a running TunD cannot be replaced. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/f /im TunD.exe', '', SW_HIDE, ewWaitUntilTerminated, Code);
  Exec(ExpandConstant('{sys}\schtasks.exe'), '/end /tn TunD', '', SW_HIDE, ewWaitUntilTerminated, Code);
  Sleep(2000);
  Result := '';
end;
