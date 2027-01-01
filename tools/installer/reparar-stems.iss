; Assistente "Instalar ou reparar separação de stems", instalado em <app>\instalador. Não instala nem registra
; nada além dos stems. Compilado pelo build-setup.bat antes do instalador principal.
#ifndef Versao
  #error Use tools\installer\build-setup.bat
#endif

[Setup]
AppName=PlayRec DAW (separação de stems)
AppVersion={#Versao}
AppPublisher=PlayRec
CreateAppDir=no
Uninstallable=no
; PRIVILEGIOS só muda no teste em pasta temporária.
#ifndef Privilegios
  #define Privilegios "admin"
#endif
PrivilegesRequired={#Privilegios}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir={#Saida}
OutputBaseFilename=PlayRecStems
Compression=lzma2/max
WizardStyle=modern
#ifdef Assinar
SignTool=assinar
#endif

[Languages]
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Code]
#include "stems.iss"

var
  Instalou: Boolean;

// O programa fica em <app>\instalador.
function PastaDoPrograma: String;
begin
  Result := ExpandConstant('{param:APP|}');
  if Result = '' then Result := ExtractFileDir(ExtractFileDir(ExpandConstant('{srcexe}')));
end;

procedure InitializeWizard;
var
  Anterior: AnsiString;
begin
  if not LoadStringFromFile(PastaDoPrograma + '\stems\instalado.txt', Anterior) then Anterior := '';
  CriarPaginasStems(wpWelcome, Trim(String(Anterior)));
  MarcaStems.Checked := True;
  MarcaStems.Visible := False;
  AtualizarRadios(nil);
  AtualizarSituacaoPython(PastaDoPrograma);
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Extra: String;
begin
  if CurStep <> ssPostInstall then exit;
  Extra := '';
  if ExpandConstant('{param:SEMMODELOS|0}') = '1' then Extra := ' -SemModelos';
  Instalou := InstalarStems(PastaDoPrograma, Extra);
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpFinished) and not Instalou then
  begin
    WizardForm.FinishedHeadingLabel.Caption := 'Separação de stems não instalada';
    WizardForm.FinishedLabel.Caption := 'O PlayRec DAW continua funcionando. Log: ' + PastaDoPrograma +
      '\stems\instalacao.log';
  end
  else if CurPageID = wpFinished then
    WizardForm.FinishedLabel.Caption := 'A separação de stems está instalada.';
end;

// Código de saída do programa: 0 instalou.
function GetCustomSetupExitCode: Integer;
begin
  if Instalou then Result := 0 else Result := 1;
end;
