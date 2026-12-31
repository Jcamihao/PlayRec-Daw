; Instalador do PlayRec DAW (Inno Setup 6). Não compilar direto: use build-setup.bat, que monta a pasta Stage.
#ifndef Versao
  #error Use tools\installer\build-setup.bat
#endif

[Setup]
AppId={{B7C0E0D2-5E5B-4F0B-9E0C-6C1D7F3A2E91}
AppName=PlayRec DAW
AppVersion={#Versao}
AppPublisher=PlayRec
DefaultDirName={autopf}\PlayRec DAW
DisableDirPage=no
DisableProgramGroupPage=yes
DefaultGroupName=PlayRec DAW
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
ChangesAssociations=yes
OutputDir={#Saida}
OutputBaseFilename=PlayRecDAW-Setup-{#Versao}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\PlayRecDAW.exe
#ifdef Assinar
SignTool=assinar
SignedUninstaller=yes
#endif

[Languages]
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Tasks]
Name: "prc"; Description: "Abrir arquivos .prc (projetos do PlayRec DAW) com o app"
Name: "areadetrabalho"; Description: "Atalho na área de trabalho"
Name: "menuiniciar"; Description: "Atalho no Menu Iniciar"

[Files]
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#VcRedist}"; DestDir: "{tmp}"; DestName: "vc_redist.x64.exe"; Flags: deleteafterinstall

[Icons]
Name: "{group}\PlayRec DAW"; Filename: "{app}\PlayRecDAW.exe"; Tasks: menuiniciar
Name: "{group}\Instalar ou reparar separação de stems"; Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; Parameters: "-NoProfile -ExecutionPolicy Bypass -File ""{app}\instalador\instalar-stems.ps1"""
Name: "{autodesktop}\PlayRec DAW"; Filename: "{app}\PlayRecDAW.exe"; Tasks: areadetrabalho

[Registry]
Root: HKA; Subkey: "Software\Classes\.prc"; ValueType: string; ValueData: "PlayRecDAW.Projeto"; Flags: uninsdeletevalue; Tasks: prc
Root: HKA; Subkey: "Software\Classes\.prc\OpenWithProgids"; ValueType: string; ValueName: "PlayRecDAW.Projeto"; ValueData: ""; Flags: uninsdeletevalue; Tasks: prc
Root: HKA; Subkey: "Software\Classes\PlayRecDAW.Projeto"; ValueType: string; ValueData: "Projeto do PlayRec DAW"; Flags: uninsdeletekey; Tasks: prc
Root: HKA; Subkey: "Software\Classes\PlayRecDAW.Projeto\DefaultIcon"; ValueType: string; ValueData: "{app}\PlayRecDAW.exe,0"; Tasks: prc
Root: HKA; Subkey: "Software\Classes\PlayRecDAW.Projeto\shell\open\command"; ValueType: string; ValueData: """{app}\PlayRecDAW.exe"" ""%1"""; Tasks: prc

[Run]
Filename: "{app}\PlayRecDAW.exe"; Description: "Abrir o PlayRec DAW"; Flags: postinstall nowait skipifsilent runasoriginaluser
Filename: "https://asio4all.org/"; Description: "Abrir a página do ASIO4ALL (driver de baixa latência, não incluído)"; Flags: postinstall shellexec nowait skipifsilent runasoriginaluser unchecked

[UninstallDelete]
; Só o que o instalador (ou o reparo) criou dentro da pasta do app. Projetos, timbres e configurações ficam.
Type: filesandordirs; Name: "{app}\stems\python"
Type: filesandordirs; Name: "{app}\stems\modelos"
Type: filesandordirs; Name: "{app}\stems\_baixando"
Type: files; Name: "{app}\stems\instalado.txt"
Type: dirifempty; Name: "{app}\stems"
Type: filesandordirs; Name: "{app}\tools\stems\__pycache__"
Type: files; Name: "{app}\pasta-projetos.txt"
Type: dirifempty; Name: "{app}"

[Messages]
ptbr.FinishedLabel=O PlayRec DAW foi instalado.%n%nPara baixa latência com placas sem driver ASIO próprio, instale o ASIO4ALL (asio4all.org). Ele não vem neste instalador.

[Code]
var
  PaginaProjetos: TInputDirWizardPage;
  PaginaStems: TWizardPage;
  MarcaStems: TNewCheckBox;
  RadioCuda, RadioCpu: TNewRadioButton;
  PrecisaReiniciar: Boolean;

function TemNvidia: Boolean;
begin
  Result := FileExists(ExpandConstant('{sys}\nvcuda.dll'));
end;

function PastaProjetosPadrao: String;
begin
  Result := ExpandConstant('{userdocs}\PlayRec DAW');
end;

procedure AtualizarRadios(Sender: TObject);
begin
  RadioCuda.Enabled := MarcaStems.Checked;
  RadioCpu.Enabled := MarcaStems.Checked;
end;

function Texto(Topo, Altura: Integer; const Conteudo: String): TNewStaticText;
begin
  Result := TNewStaticText.Create(PaginaStems);
  Result.Parent := PaginaStems.Surface;
  Result.Top := ScaleY(Topo);
  Result.Width := PaginaStems.SurfaceWidth;
  Result.Height := ScaleY(Altura);
  Result.AutoSize := False;
  Result.WordWrap := True;
  Result.Caption := Conteudo;
end;

procedure InitializeWizard;
var
  Detectada: String;
begin
  PaginaProjetos := CreateInputDirPage(wpSelectDir, 'Pasta dos projetos',
    'Onde o PlayRec DAW salva e procura os seus projetos',
    'Cada projeto ganha uma pasta própria aqui dentro. Desinstalar o app não apaga nada dela.', False, '');
  PaginaProjetos.Add('');
  PaginaProjetos.Values[0] := GetPreviousData('PastaProjetos', PastaProjetosPadrao);

  PaginaStems := CreateCustomPage(PaginaProjetos.ID, 'Separação de stems (IA)',
    'Opcional: separa voz, bateria, baixo e outros de um áudio');

  MarcaStems := TNewCheckBox.Create(PaginaStems);
  MarcaStems.Parent := PaginaStems.Surface;
  MarcaStems.Width := PaginaStems.SurfaceWidth;
  MarcaStems.Height := ScaleY(20);
  MarcaStems.Caption := 'Instalar a separação de stems (baixa da internet durante a instalação)';
  MarcaStems.OnClick := @AtualizarRadios;

  RadioCuda := TNewRadioButton.Create(PaginaStems);
  RadioCuda.Parent := PaginaStems.Surface;
  RadioCuda.Left := ScaleX(20);
  RadioCuda.Top := ScaleY(30);
  RadioCuda.Width := PaginaStems.SurfaceWidth - ScaleX(20);
  RadioCuda.Height := ScaleY(20);
  RadioCuda.Caption := 'Placa NVIDIA (CUDA): baixa cerca de 4,6 GB, ocupa cerca de 9 GB';

  RadioCpu := TNewRadioButton.Create(PaginaStems);
  RadioCpu.Parent := PaginaStems.Surface;
  RadioCpu.Left := ScaleX(20);
  RadioCpu.Top := ScaleY(54);
  RadioCpu.Width := PaginaStems.SurfaceWidth - ScaleX(20);
  RadioCpu.Height := ScaleY(20);
  RadioCpu.Caption := 'Só processador (mais lento): baixa cerca de 1,4 GB, ocupa cerca de 3 GB';

  if TemNvidia then Detectada := 'placa NVIDIA' else Detectada := 'nenhuma placa NVIDIA';
  Texto(84, 100, 'Detectado neste computador: ' + Detectada + '.' + #13#10#13#10 +
    'Se o download falhar, o app é instalado assim mesmo. Para instalar ou reparar depois: ' +
    'Menu Iniciar, "Instalar ou reparar separação de stems".' + #13#10 +
    'Os modelos de IA são de terceiros; a licença dos pesos do demucs restringe uso comercial.');

  if GetPreviousData('Variante', '') = 'cpu' then RadioCpu.Checked := True
  else if GetPreviousData('Variante', '') = 'cuda' then RadioCuda.Checked := True
  else if TemNvidia then RadioCuda.Checked := True
  else RadioCpu.Checked := True;
  AtualizarRadios(nil);
end;

function Variante: String;
begin
  if RadioCuda.Checked then Result := 'cuda' else Result := 'cpu';
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'PastaProjetos', PaginaProjetos.Values[0]);
  SetPreviousData(PreviousDataKey, 'Variante', Variante);
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo,
  MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := MemoDirInfo + NewLine + NewLine + 'Pasta dos projetos:' + NewLine + Space + PaginaProjetos.Values[0] +
    NewLine + NewLine + 'Separação de stems:' + NewLine + Space;
  if not MarcaStems.Checked then Result := Result + 'não instalar'
  else if RadioCuda.Checked then Result := Result + 'instalar (NVIDIA)'
  else Result := Result + 'instalar (só processador)';
  if MemoTasksInfo <> '' then Result := Result + NewLine + NewLine + MemoTasksInfo;
end;

// Escolha igual ao padrão: não grava nada, e cada usuário do computador usa os próprios Documentos.
procedure GravarPastaProjetos;
var
  Arquivo, Pasta: String;
  Linhas: TArrayOfString;
begin
  Arquivo := ExpandConstant('{app}\pasta-projetos.txt');
  Pasta := RemoveBackslashUnlessRoot(Trim(PaginaProjetos.Values[0]));
  if CompareText(Pasta, PastaProjetosPadrao) = 0 then
    DeleteFile(Arquivo)
  else
  begin
    SetArrayLength(Linhas, 1);
    Linhas[0] := Pasta;
    SaveStringsToUTF8File(Arquivo, Linhas, False);
  end;
end;

procedure InstalarRuntime;
var
  Codigo: Integer;
begin
  WizardForm.StatusLabel.Caption := 'Instalando o Microsoft Visual C++ Runtime...';
  if not Exec(ExpandConstant('{tmp}\vc_redist.x64.exe'), '/install /quiet /norestart', '', SW_HIDE,
    ewWaitUntilTerminated, Codigo) then Codigo := -1;
  // 3010: pede reinício. 1638: já há uma versão mais nova.
  if Codigo = 3010 then PrecisaReiniciar := True
  else if (Codigo <> 0) and (Codigo <> 1638) then
    SuppressibleMsgBox('O Visual C++ Runtime não foi instalado (código ' + IntToStr(Codigo) +
      '). Se o PlayRec DAW não abrir, instale o "Visual C++ Redistributable x64" da Microsoft.',
      mbError, MB_OK, IDOK);
end;

procedure InstalarStems;
var
  Codigo, Mostrar: Integer;
  Parametros: String;
begin
  WizardForm.StatusLabel.Caption := 'Instalando a separação de stems (acompanhe na janela que abriu)...';
  Parametros := '-NoProfile -ExecutionPolicy Bypass -File "' + ExpandConstant('{app}\instalador\instalar-stems.ps1') +
    '" -Variante ' + Variante;
  Mostrar := SW_SHOWNORMAL;
  if WizardSilent then
  begin
    Parametros := Parametros + ' -Silencioso';
    Mostrar := SW_HIDE;
  end;
  if not Exec(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'), Parametros, '', Mostrar,
    ewWaitUntilTerminated, Codigo) then Codigo := -1;
  if Codigo <> 0 then
    SuppressibleMsgBox('A separação de stems não foi instalada. O PlayRec DAW funciona sem ela.' + #13#10 +
      'Para tentar de novo: Menu Iniciar, "Instalar ou reparar separação de stems".', mbInformation, MB_OK, IDOK);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssPostInstall then exit;
  GravarPastaProjetos;
  InstalarRuntime;
  if MarcaStems.Checked then InstalarStems;
end;

function NeedRestart: Boolean;
begin
  Result := PrecisaReiniciar;
end;
