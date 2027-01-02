// Parte comum do [Code] do instalador (playrec.iss) e do reparo (reparar-stems.iss):
// tela de opções dos stems e instalação dentro do próprio assistente, sem janela de console.
var
  PaginaStems: TWizardPage;
  MarcaStems: TNewCheckBox;
  RadioCuda, RadioCpu: TNewRadioButton;
  SituacaoPython: TNewStaticText;
  Progresso: TOutputProgressWizardPage;
  Registro: TNewMemo;
  BotaoCancelar: TNewButton;
  PastaDoApp, Motivo, Etapa, Instalada, PastaConferida: String;
  Cancelando: Boolean;

function TemNvidia: Boolean;
begin
  Result := FileExists(ExpandConstant('{sys}\nvcuda.dll'));
end;

function Variante: String;
begin
  if RadioCuda.Checked then Result := 'cuda' else Result := 'cpu';
end;

// Versões registradas pelos instaladores do python.org (PEP 514), só para informar.
procedure JuntarPython(Raiz: Integer; var Achados: String);
var
  Nomes: TArrayOfString;
  I: Integer;
begin
  if not RegGetSubkeyNames(Raiz, 'Software\Python\PythonCore', Nomes) then exit;
  for I := 0 to GetArrayLength(Nomes) - 1 do
    if Pos(Nomes[I], Achados) = 0 then
    begin
      if Achados <> '' then Achados := Achados + ', ';
      Achados := Achados + Nomes[I];
    end;
end;

procedure AtualizarRadios(Sender: TObject);
begin
  RadioCuda.Enabled := MarcaStems.Checked;
  RadioCpu.Enabled := MarcaStems.Checked;
end;

// Variante ('cuda' ou 'cpu') que o instalar-stems.ps1 grava só quando termina; vazio: não há instalação completa.
function StemsInstalados(const App: String): String;
var
  Marca: AnsiString;
begin
  if LoadStringFromFile(App + '\stems\instalado.txt', Marca) then Result := Trim(String(Marca)) else Result := '';
end;

procedure AtualizarSituacaoPython(const App: String);
var
  Achados, Proprio: String;
begin
  Achados := '';
  JuntarPython(HKCU, Achados);
  JuntarPython(HKLM, Achados);
  if Achados = '' then Achados := 'não encontrado' else Achados := 'encontrado, versão ' + Achados;
  Instalada := StemsInstalados(App);
  if Instalada = 'cuda' then Instalada := 'NVIDIA' else if Instalada = 'cpu' then Instalada := 'só processador';
  // No instalador principal, quem já tem os stems não baixa de novo, a menos que marque a caixa.
  if MarcaStems.Visible then
  begin
    if Instalada = '' then
      MarcaStems.Caption := 'Instalar a separação de stems (baixa da internet durante a instalação)'
    else
      MarcaStems.Caption := 'Reinstalar a separação de stems (baixa tudo de novo)';
    if (Instalada <> '') and (PastaConferida <> App) then MarcaStems.Checked := False;
    PastaConferida := App;
    AtualizarRadios(nil);
  end;
  if Instalada <> '' then
    Proprio := 'A separação de stems já está instalada (' + Instalada + ').'
  else if FileExists(App + '\stems\python\python.exe') then
    Proprio := 'A instalação anterior dos stems não terminou; instalar de novo a refaz.'
  else
    Proprio := 'O PlayRec DAW instala o próprio Python 3.12 (baixa cerca de 13 MB, ocupa cerca de 40 MB).';
  SituacaoPython.Caption := 'Python no sistema: ' + Achados + '. Ele não é usado nem alterado.' + #13#10 + Proprio;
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

function Radio(Topo: Integer; const Conteudo: String): TNewRadioButton;
begin
  Result := TNewRadioButton.Create(PaginaStems);
  Result.Parent := PaginaStems.Surface;
  Result.Left := ScaleX(20);
  Result.Top := ScaleY(Topo);
  Result.Width := PaginaStems.SurfaceWidth - ScaleX(20);
  Result.Height := ScaleY(20);
  Result.Caption := Conteudo;
end;

procedure Cancelar(Sender: TObject);
begin
  Cancelando := True;
  BotaoCancelar.Enabled := False;
  Progresso.SetText('Cancelando...', '');
  SaveStringToFile(PastaDoApp + '\stems\cancelar', '', False);
end;

procedure CriarPaginasStems(Depois: Integer; const VarianteAnterior: String);
var
  Detectada: String;
begin
  PaginaStems := CreateCustomPage(Depois, 'Separação de stems (IA)',
    'Separa voz, bateria, baixo e outros de um áudio');

  MarcaStems := TNewCheckBox.Create(PaginaStems);
  MarcaStems.Parent := PaginaStems.Surface;
  MarcaStems.Width := PaginaStems.SurfaceWidth;
  MarcaStems.Height := ScaleY(20);
  MarcaStems.Caption := 'Instalar a separação de stems (baixa da internet durante a instalação)';
  MarcaStems.OnClick := @AtualizarRadios;

  RadioCuda := Radio(24, 'Placa NVIDIA (CUDA): baixa cerca de 5,7 GB, ocupa cerca de 10 GB');
  RadioCpu := Radio(46, 'Só processador (mais lento): baixa cerca de 1,4 GB, ocupa cerca de 3 GB');
  SituacaoPython := Texto(76, 52, '');

  if TemNvidia then Detectada := 'placa NVIDIA' else Detectada := 'nenhuma placa NVIDIA';
  Texto(132, 90, 'Detectado neste computador: ' + Detectada + '.' + #13#10 +
    'Se falhar ou for cancelado, o app continua instalado. Reparo: Menu Iniciar, ' +
    '"Instalar ou reparar separação de stems".' + #13#10 +
    'Os modelos de IA são de terceiros; a licença dos pesos do demucs restringe uso comercial.');

  if VarianteAnterior = 'cpu' then RadioCpu.Checked := True
  else if (VarianteAnterior = 'cuda') or TemNvidia then RadioCuda.Checked := True
  else RadioCpu.Checked := True;
  AtualizarRadios(nil);

  Progresso := CreateOutputProgressPage('Separação de stems (IA)', 'Instalando dentro desta janela; não feche.');
  Registro := TNewMemo.Create(Progresso);
  Registro.Parent := Progresso.Surface;
  Registro.Top := Progresso.ProgressBar.Top + Progresso.ProgressBar.Height + ScaleY(8);
  Registro.Width := Progresso.SurfaceWidth;
  Registro.Height := Progresso.SurfaceHeight - Registro.Top - ScaleY(30);
  Registro.ScrollBars := ssVertical;
  Registro.ReadOnly := True;
  Registro.WordWrap := True;

  BotaoCancelar := TNewButton.Create(Progresso);
  BotaoCancelar.Parent := Progresso.Surface;
  BotaoCancelar.Width := ScaleX(90);
  BotaoCancelar.Height := ScaleY(23);
  BotaoCancelar.Left := Progresso.SurfaceWidth - BotaoCancelar.Width;
  BotaoCancelar.Top := Progresso.SurfaceHeight - BotaoCancelar.Height;
  BotaoCancelar.Caption := 'Cancelar';
  BotaoCancelar.OnClick := @Cancelar;
end;

// "a b" em dois números.
procedure Partir(const S: String; var A, B: Int64);
var
  P: Integer;
begin
  P := Pos(' ', S);
  A := StrToInt64Def(Copy(S, 1, P - 1), 0);
  B := StrToInt64Def(Copy(S, P + 1, Length(S)), 0);
end;

// Chamada a cada linha do script (e a cada sinal de vida): é o que mantém a janela respondendo.
procedure LerSaida(const S: String; const Error, FirstLine: Boolean);
var
  Feito, Total: Int64;
  Resto: String;
begin
  Log(S);
  if Pos('@@PROG ', S) = 1 then
  begin
    Partir(Copy(S, 8, Length(S)), Feito, Total);
    if Total > 0 then
    begin
      Progresso.ProgressBar.Style := npbstNormal;
      Progresso.SetText(Etapa, IntToStr(Feito div 1048576) + ' MB de ' + IntToStr(Total div 1048576) + ' MB');
      Progresso.SetProgress((Feito * 1000) div Total, 1000);
    end
    else
    begin
      Progresso.SetText(Etapa, '');
      Progresso.ProgressBar.Style := npbstMarquee;
    end;
  end
  else if Pos('@@ETAPA ', S) = 1 then
  begin
    Resto := Copy(S, 9, Length(S));  // "n de nome"
    Etapa := 'Etapa ' + Copy(Resto, 1, Pos(' ', Resto) - 1);
    Delete(Resto, 1, Pos(' ', Resto));
    Etapa := Etapa + ' de ' + Copy(Resto, 1, Pos(' ', Resto) - 1);
    Delete(Resto, 1, Pos(' ', Resto));
    Etapa := Etapa + ': ' + Resto;
    Progresso.ProgressBar.Style := npbstMarquee;
    Progresso.SetText(Etapa, '');
  end
  else if Pos('@@ERRO ', S) = 1 then
    Motivo := Copy(S, 8, Length(S))
  else if S = '@@.' then
    Progresso.SetText(Progresso.Msg1Label.Caption, Progresso.Msg2Label.Caption)
  else
  begin
    if Registro.Lines.Count > 400 then Registro.Lines.Delete(0);
    Registro.Lines.Add(S);
    SendMessage(Registro.Handle, $0115, 7, 0);  // WM_VSCROLL, SB_BOTTOM
    Progresso.SetText(Progresso.Msg1Label.Caption, Progresso.Msg2Label.Caption);
  end;
end;

// Roda instalar-stems.ps1 escondido. False: falhou ou foi cancelado (já avisado).
function InstalarStems(const App, Extra: String): Boolean;
var
  Codigo: Integer;
  Parametros, Aviso: String;
begin
  PastaDoApp := App;
  Motivo := '';
  Cancelando := False;
  Etapa := 'Preparando';
  Registro.Lines.Clear;
  BotaoCancelar.Enabled := True;
  Parametros := '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "' + App +
    '\instalador\instalar-stems.ps1" -App "' + App + '" -Variante ' + Variante + Extra;
  Progresso.SetText(Etapa, '');
  Progresso.SetProgress(0, 1000);
  Progresso.Show;
  try
    try
      if not ExecAndLogOutput(ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe'), Parametros, '', SW_HIDE,
        ewWaitUntilTerminated, Codigo, @LerSaida) then
      begin
        Motivo := SysErrorMessage(Codigo);
        Codigo := -1;
      end;
    except
      Motivo := GetExceptionMessage;
      Codigo := -1;
    end;
  finally
    Progresso.Hide;
  end;
  Log('Stems: código ' + IntToStr(Codigo));
  Result := Codigo = 0;
  if Result then exit;
  if Codigo = 2 then
    Aviso := 'A instalação da separação de stems foi cancelada.'
  else
  begin
    if Motivo = '' then Motivo := 'código ' + IntToStr(Codigo);
    Aviso := 'A separação de stems não foi instalada.' + #13#10#13#10 + 'Motivo: ' + Motivo + #13#10#13#10 +
      'Log completo: ' + App + '\stems\instalacao.log';
  end;
  SuppressibleMsgBox(Aviso + #13#10#13#10 + 'O PlayRec DAW continua instalado. Para tentar de novo: Menu Iniciar, ' +
    '"Instalar ou reparar separação de stems".', mbInformation, MB_OK, IDOK);
end;
