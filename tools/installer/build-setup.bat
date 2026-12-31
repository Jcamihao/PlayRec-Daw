@echo off
rem Gera build\installer\PlayRecDAW-Setup-<versao>.exe. Opcoes: -SemBuild (usa o exe ja compilado).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build-setup.ps1" %*
exit /b %ERRORLEVEL%
