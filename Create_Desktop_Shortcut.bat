@echo off
setlocal

set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"

set "TARGET=%SCRIPT_DIR%\run_toolhub.bat"
set "ICON=%SCRIPT_DIR%\assets\icons\hpl2_toolhub.ico"

if not exist "%TARGET%" (
    echo Error: run_toolhub.bat not found in "%SCRIPT_DIR%".
    pause
    exit /b 1
)

echo Creating HPL2 Toolhub shortcuts with the official studio icon...

powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ws = New-Object -ComObject WScript.Shell; " ^
  "$desk = [Environment]::GetFolderPath('Desktop'); " ^
  "$sc1 = $ws.CreateShortcut((Join-Path $desk 'HPL2 Toolhub.lnk')); " ^
  "$sc1.TargetPath = $env:TARGET; " ^
  "$sc1.WorkingDirectory = $env:SCRIPT_DIR; " ^
  "$sc1.IconLocation = ($env:ICON + ',0'); " ^
  "$sc1.WindowStyle = 7; " ^
  "$sc1.Description = 'HPL2 Toolhub - Unified Studio Suite for Amnesia: The Dark Descent'; " ^
  "$sc1.Save(); " ^
  "$startMenu = Join-Path ([Environment]::GetFolderPath('Programs')) 'HPL2 Toolhub.lnk'; " ^
  "$sc2 = $ws.CreateShortcut($startMenu); " ^
  "$sc2.TargetPath = $env:TARGET; " ^
  "$sc2.WorkingDirectory = $env:SCRIPT_DIR; " ^
  "$sc2.IconLocation = ($env:ICON + ',0'); " ^
  "$sc2.WindowStyle = 7; " ^
  "$sc2.Description = 'HPL2 Toolhub - Unified Studio Suite for Amnesia: The Dark Descent'; " ^
  "$sc2.Save(); " ^
  "Write-Host 'Created Desktop & Start Menu shortcuts successfully!'"

if errorlevel 1 (
    echo.
    echo Error: Failed to create Windows shortcuts.
    pause
    exit /b 1
)

echo.
echo Done! You can now launch HPL2 Toolhub from your Desktop or Start Menu.
pause
