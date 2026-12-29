; 霞云内存球 - Inno Setup 安装脚本
#define AppName "霞云内存球"
#define AppVersion "1.0.0"
#define AppExeName "MemoryOrb.exe"

[Setup]
AppId={{A7E3C9D2-5B41-4F8E-9C26-7D1B84E2F603}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=MemoryOrb
AppVerName={#AppName} {#AppVersion}
DefaultDirName={localappdata}\MemoryOrb
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=..\dist
OutputBaseFilename=霞云内存球安装包_v1.0
SetupIconFile=..\app.ico
UninstallDisplayIcon={app}\MemoryOrb.exe
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
CloseApplications=no
RestartApplications=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "chinesesimplified"; MessagesFile: "ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "autostart"; Description: "开机自动启动"; GroupDescription: "启动选项"

[Files]
Source: "..\build\installer_payload\MemoryOrb.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"
Name: "{group}\卸载 {#AppName}"; Filename: "{uninstallexe}"; WorkingDir: "{app}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "MemoryOrb"; ValueData: """{app}\{#AppExeName}"""; Tasks: autostart; Flags: uninsdeletevalue

[Run]
Filename: "{app}\{#AppExeName}"; Description: "立即启动{#AppName}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}\WebView2Data"
Type: files; Name: "{app}\config.json"
Type: files; Name: "{app}\*.log"
Type: dirifempty; Name: "{app}"

[Code]
function IsWebView2Installed(): Boolean;
var S: String;
begin
  S := '';
  if RegQueryStringValue(HKEY_LOCAL_MACHINE, 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', S) and (S <> '') then
    Result := True
  else if RegQueryStringValue(HKEY_LOCAL_MACHINE, 'SOFTWARE\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', S) and (S <> '') then
    Result := True
  else if RegQueryStringValue(HKEY_CURRENT_USER, 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', S) and (S <> '') then
    Result := True
  else
    Result := False;
end;

procedure KillRunningApp();
var RC: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /T /IM MemoryOrb.exe', '', SW_HIDE, ewWaitUntilTerminated, RC);
  Sleep(1200);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  KillRunningApp();
  Result := '';
end;

procedure CurStepChanged(CurStep: TSetupStep);
var Pv, RC: Integer; BVal: Boolean; Tmp, Ps: String;
begin
  if CurStep = ssInstall then
  begin
    DelTree(ExpandConstant('{app}\runtimes'), True, True, True);
    DelTree(ExpandConstant('{app}\web'), True, True, True);
    DeleteFile(ExpandConstant('{app}\MemoryOrb.dll'));
    DeleteFile(ExpandConstant('{app}\MemoryOrb.deps.json'));
    DeleteFile(ExpandConstant('{app}\MemoryOrb.runtimeconfig.json'));
    DeleteFile(ExpandConstant('{app}\MemoryOrb.pdb'));
    DeleteFile(ExpandConstant('{app}\WebView2Loader.dll'));
    DeleteFile(ExpandConstant('{app}\WinRT.Runtime.dll'));
    DeleteFile(ExpandConstant('{app}\Microsoft.Windows.SDK.NET.dll'));
    DeleteFile(ExpandConstant('{app}\Microsoft.Web.WebView2.Core.dll'));
    DeleteFile(ExpandConstant('{app}\Microsoft.Web.WebView2.Wpf.dll'));
    DeleteFile(ExpandConstant('{app}\Microsoft.Web.WebView2.WinForms.dll'));
    DeleteFile(ExpandConstant('{app}\Microsoft.Web.WebView2.Core.xml'));
    DeleteFile(ExpandConstant('{app}\Microsoft.Web.WebView2.Wpf.xml'));
    DeleteFile(ExpandConstant('{app}\Microsoft.Web.WebView2.WinForms.xml'));
    if WizardIsTaskSelected('autostart') then Pv := 1 else Pv := 0;
    RegWriteDWordValue(HKEY_CURRENT_USER, 'Software\MemoryOrb', 'AutoStartPreference', Pv);
    if Pv = 0 then
    begin
      BVal := RegDeleteValue(HKEY_CURRENT_USER, 'Software\Microsoft\Windows\CurrentVersion\Run', 'MemoryOrb');
    end;
  end;
  if CurStep = ssPostInstall then
  begin
    if not IsWebView2Installed() then
    begin
      Tmp := ExpandConstant('{tmp}\MicrosoftEdgeWebView2Setup.exe');
      Ps := '[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12; Invoke-WebRequest -Uri "https://go.microsoft.com/fwlink/p/?LinkId=2124703" -OutFile "' + Tmp + '" -UseBasicParsing';
      if Exec('powershell.exe', '-NoProfile -ExecutionPolicy Bypass -Command "' + Ps + '"', '', SW_HIDE, ewWaitUntilTerminated, RC) then
        Exec(Tmp, '/silent /install', '', SW_SHOW, ewWaitUntilTerminated, RC);
    end;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var BVal: Boolean;
begin
  if CurUninstallStep = usUninstall then
  begin
    KillRunningApp();
    Sleep(1000);
    BVal := RegDeleteValue(HKEY_CURRENT_USER, 'Software\Microsoft\Windows\CurrentVersion\Run', 'MemoryOrb');
    RegDeleteKeyIncludingSubkeys(HKEY_CURRENT_USER, 'Software\MemoryOrb');
  end
  else if CurUninstallStep = usPostUninstall then
  begin
    DelTree(ExpandConstant('{app}\WebView2Data'), True, True, True);
    DeleteFile(ExpandConstant('{app}\config.json'));
    DeleteFile(ExpandConstant('{app}\error.log'));
    DeleteFile(ExpandConstant('{app}\web_console.log'));
    RemoveDir(ExpandConstant('{app}'));
    RegDeleteKeyIncludingSubkeys(HKEY_CURRENT_USER, 'Software\MemoryOrb');
  end;
end;
