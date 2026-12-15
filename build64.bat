@echo off
rem M8AX - Compilacion Rapida Con Visual Studio, Sin Abrir VS Code.
rem Doble Clic Y A Esperar: Configura En 64 Bits Y Compila Release.
rem Para 32 Bits Esta El build32.bat, Igual De Facil.
rem
rem M8AX - Lo Que Hace Falta Para Compilar, Por Si Se Me Olvida O Es Otro PC:
rem   1. Visual Studio Con C++ ( El Compilador MSVC, Marcando Desarrollo
rem      Para El Escritorio Con C++ Al Instalar ). Vale El Visual Studio
rem      Normal O Las Build Tools, Lo Que Haya.
rem   2. CMake, En El PATH O En C:\Utilidades-Pc\cmake-*\bin, Que Este
rem      .bat Lo Busca En Los Dos Sitios.
rem Nada Mas: Sin Librerias Externas Que Instalar, Todo Va En El Codigo.
rem Y El Exe Que Sale Es Standalone: Se Lo Pasas A Quien Sea Y Funciona
rem Sin Instalar Nada, Solo Su config.ini Al Lado Con Su Wallet.
setlocal
cd /d %~dp0
rem M8AX - Primero Busco CMake En El PATH, Que Es Lo Normal.
rem Si No Esta, Lo Busco Donde Lo Tengo Yo Y En Los Sitios Tipicos,
rem Que A Mi Me Paso: CMake Instalado Pero El .bat No Lo Veia.
set "CMAKE="
where cmake >nul 2>nul
if not errorlevel 1 set "CMAKE=cmake"
if not defined CMAKE (
  for /d %%D in ("C:\Utilidades-Pc\cmake-*") do (
    if exist "%%D\bin\cmake.exe" set "CMAKE=%%D\bin\cmake.exe"
  )
)
if not defined CMAKE if exist "C:\Utilidades-Pc\cmake\bin\cmake.exe" set "CMAKE=C:\Utilidades-Pc\cmake\bin\cmake.exe"
if not defined CMAKE if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "CMAKE=%ProgramFiles%\CMake\bin\cmake.exe"
if not defined CMAKE if exist "%ProgramFiles(x86)%\CMake\bin\cmake.exe" set "CMAKE=%ProgramFiles(x86)%\CMake\bin\cmake.exe"
if not defined CMAKE (
  echo [ERROR] No Encuentro CMake Ni En El PATH Ni En C:\Utilidades-Pc.
  echo Instala CMake O Pon Su Carpeta bin En El PATH Y Reintenta.
  pause
  exit /b 1
)
echo Uso CMake: %CMAKE%
echo Configurando Con Visual Studio, 64 Bits...
"%CMAKE%" -S . -B build -A x64
if errorlevel 1 goto :error
echo Compilando Release...
"%CMAKE%" --build build --config Release
if errorlevel 1 goto :error
echo.
copy /Y "build\Release\M8AX-NerdMiner-PC.exe" "M8AX-NerdMiner-PC-x64.exe" >nul
echo OK. Ejecutable M8AX-NerdMiner-PC-x64.exe Junto A Este .bat
echo Recuerda Editar config.ini Junto Al .exe Y Poner TU Wallet.
pause
exit /b 0
:error
echo [ERROR] La Compilacion Ha Fallado. Mira Los Mensajes De Arriba.
echo Si El Generador No Es El De Visual Studio, Borra La Carpeta build Y Reintenta.
pause
exit /b 1