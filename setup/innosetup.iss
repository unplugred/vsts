;BASED ON DISCODSP'S INNO SETUP SCRIPT

[Setup]
DisableDirPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UsedUserAreasWarning=no
AppName={#PluginName}
AppPublisherURL=https://vst.unplug.red/
AppSupportURL=https://vst.unplug.red/
AppUpdatesURL=https://vst.unplug.red/
AppVerName={#PluginName}
AppVersion=1.0
Compression=lzma2/ultra64
DefaultDirName={commonpf}\UnplugRed\
DefaultGroupName=UnplugRed
DisableReadyPage=false
DisableWelcomePage=no
LanguageDetectionMethod=uilanguage
#ifdef NoPaid
OutputBaseFilename={#PluginName} Installer
#elif "paid" == Version
OutputBaseFilename={#PluginName} Installer
#else
OutputBaseFilename={#PluginName} Free Installer
#endif
SetupIconFile=assets\icon.ico
ShowLanguageDialog=no
VersionInfoCompany=UnplugRed
VersionInfoCopyright=UnplugRed
VersionInfoDescription={#PluginName}
VersionInfoProductName={#PluginName}
VersionInfoProductVersion=1.0
VersionInfoVersion=1.0
WizardImageFile=assets\image\{#PluginName}.png
WizardImageStretch=true
WizardSmallImageFile=assets\smallimage\{#PluginName}.png

[Files]
Source: "build_win\{#Version}\{#PluginName}.vst3"; DestDir: "{commoncf64}\VST3\UnplugRed\"; Components: VST3; Flags: ignoreversion
Source: "build_win\{#Version}\{#PluginName}.clap"; DestDir: {code:GetDir|0}; Components: CLAP; Flags: ignoreversion
#ifdef Standalone
Source: "build_win\{#Version}\{#PluginName}.exe"; DestDir: {code:GetDir|1}; Components: Standalone; Flags: ignoreversion
#endif

#ifdef Bundle
Source: "build_win\{#Version}\{#Bundle}.vst3"; DestDir: "{commoncf64}\VST3\UnplugRed\"; Components: VST3; Flags: ignoreversion
Source: "build_win\{#Version}\{#Bundle}.clap"; DestDir: {code:GetDir|0}; Components: CLAP; Flags: ignoreversion
#ifdef Standalone
Source: "build_win\{#Version}\{#Bundle}.exe"; DestDir: {code:GetDir|1}; Components: Standalone; Flags: ignoreversion
#endif
#endif

#ifdef OtherData
Source: "build_win\other\{#PluginName}\*"; DestDir: "{commoncf64}\VST3\UnplugRed\"; Components: VST3; Flags: recursesubdirs onlyifdoesntexist
Source: "build_win\other\{#PluginName}\*"; DestDir: "{code:GetDir|0}"; Components: CLAP; Flags: recursesubdirs onlyifdoesntexist
#ifdef Standalone
Source: "build_win\other\{#PluginName}\*"; DestDir: "{code:GetDir|1}"; Components: Standalone; Flags: recursesubdirs onlyifdoesntexist
#endif
#endif

Source: "assets\pages\aristo.png"; DestDir: {tmp}; Flags: dontcopy noencryption nocompression

[Icons]
Name: {group}\Uninstall {#PluginName}; Filename: {uninstallexe}

[Types]
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "VST3"; Description: "VST3"; Types: custom;
Name: "CLAP"; Description: "CLAP"; Types: custom;
#ifdef Standalone
Name: "Standalone"; Description: "Standalone"; Types: custom;
#endif

[Messages]
WelcomeLabel1=WELCOME TO THE INSTALLATION EXPERIENCE.
WelcomeLabel2=This will install [name] on your computer.%nYou will be guided through the steps necessary to install this software.

WizardSelectComponents=Select formats
SelectComponentsDesc=Which formats should be installed?
SelectComponentsLabel2=Select the formats you wish to install.%nIf you're unsure, click next.
ReadyMemoComponents=Selected formats:

FinishedHeadingLabel=THANKS FOR INSTALLING!
FinishedLabelNoIcons=[name] has been installed.%nPlease restart your DAW, and then rescan for new plugins.
FinishedLabel=[name] has been installed.%nPlease restart your DAW, and then rescan for new plugins.

[Code]
var
  AristoBitmap : TBitmapImage;
  DirPage: TInputDirWizardPage;
  TypesComboOnChangePrev: TNotifyEvent;

procedure ComponentsListCheckChanges;
begin
  WizardForm.NextButton.Enabled := (WizardSelectedComponents(False) <> '');
end;

procedure ComponentsListClickCheck(Sender: TObject);
begin
  ComponentsListCheckChanges;
end;

procedure TypesComboOnChange(Sender: TObject);
begin
  TypesComboOnChangePrev(Sender);
  ComponentsListCheckChanges;
end;

procedure InitializeWizard;
begin
  AristoBitmap          := TBitmapImage.Create(WizardForm);
  AristoBitmap.Parent   := WizardForm.WelcomePage;
  AristoBitmap.AutoSize := True;
  AristoBitmap.Left     := (WizardForm.WizardBitmapImage.Left + WizardForm.WizardBitmapImage.Width + ((WizardForm.WelcomeLabel2.Width - AristoBitmap.Width) div 2));
  AristoBitmap.Top      := ((WizardForm.WelcomeLabel2.Top + WizardForm.WizardBitmapImage.Top + WizardForm.WizardBitmapImage.Height - AristoBitmap.Height) div 2);
  AristoBitmap.Visible  := True;
  ExtractTemporaryFiles('aristo.png');
  AristoBitmap.Bitmap.LoadFromFile(ExpandConstant('{tmp}\aristo.png'));
  // Resize WelcomeLabel2 height to be able see AristoBitmap control.
  WizardForm.WelcomeLabel2.Height := WizardForm.WelcomeLabel2.Height - (AristoBitmap.Height + ScaleY(8));
  // This will not work...
  // AristoBitmap.BringToFront();

  WizardForm.ComponentsList.OnClickCheck := @ComponentsListClickCheck;
  TypesComboOnChangePrev := WizardForm.TypesCombo.OnChange;
  WizardForm.TypesCombo.OnChange := @TypesComboOnChange;

  DirPage := CreateInputDirPage(wpSelectComponents,
  'Confirm Plugin Directory', '',
  'Select the folder in which setup should install the plugins, then click Next.',
  False, '');

  DirPage.Add('CLAP folder');
  DirPage.Values[0] := GetPreviousData('CLAP', ExpandConstant('{reg:HKLM\SOFTWARE\CLAP,CLAPPluginsPath|{commonpf}\Common Files\CLAP\UnplugRed}'));
#ifdef Standalone
  DirPage.Add('Standalone folder');
  DirPage.Values[1] := GetPreviousData('Standalone', ExpandConstant('{reg:HKLM\SOFTWARE\CLAP,CLAPPluginsPath|{commonpf}\Common Files\CLAP\UnplugRed}'));
#endif
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = DirPage.ID then
  begin
    DirPage.Buttons[0].Enabled := WizardIsComponentSelected('CLAP');
    DirPage.PromptLabels[0].Enabled := DirPage.Buttons[0].Enabled;
    DirPage.Edits[0].Enabled := DirPage.Buttons[0].Enabled;

#ifdef Standalone
    DirPage.Buttons[1].Enabled := WizardIsComponentSelected('Standalone');
    DirPage.PromptLabels[1].Enabled := DirPage.Buttons[1].Enabled;
    DirPage.Edits[1].Enabled := DirPage.Buttons[1].Enabled;
#endif
  end;

  if CurPageID = wpSelectComponents then
  begin
    ComponentsListCheckChanges;
  end;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  if PageID = DirPage.ID then
  begin
#ifdef Standalone
    If (not WizardIsComponentSelected('CLAP')) and (not WizardIsComponentSelected('Standalone')) then
#else
    If (not WizardIsComponentSelected('CLAP')) then
#endif
      begin
        Result := True
      end;
  end;
end;

function GetDir(Param: string): string;
begin
    Result := DirPage.Values[StrToInt(Param)];
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'CLAP', DirPage.Values[0]);
#ifdef Standalone
  SetPreviousData(PreviousDataKey, 'Standalone', DirPage.Values[1]);
#endif
end;