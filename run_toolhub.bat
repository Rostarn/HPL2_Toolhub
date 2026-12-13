@echo off
setlocal EnableExtensions EnableDelayedExpansion

set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"

set "CONFIG_DIR=%APPDATA%\HPL2_Toolhub"
set "CONFIG_FILE=%CONFIG_DIR%\gamedir.txt"

REM Locate HPL2_Toolhub.exe (extracted release or source build)
set "BIN="
if exist "%SCRIPT_DIR%\HPL2_Toolhub.exe" set "BIN=%SCRIPT_DIR%\HPL2_Toolhub.exe"
if not defined BIN if exist "%SCRIPT_DIR%\build\Release\HPL2_Toolhub.exe" set "BIN=%SCRIPT_DIR%\build\Release\HPL2_Toolhub.exe"
if not defined BIN if exist "%SCRIPT_DIR%\build\HPL2_Toolhub.exe" set "BIN=%SCRIPT_DIR%\build\HPL2_Toolhub.exe"

if not defined BIN (
    echo Error: HPL2_Toolhub.exe not found next to run_toolhub.bat.
    pause
    exit /b 1
)

set "GAMEDIR="
set "GAMEDIR_ARG="

REM Parse optional --gamedir argument
if /I "%~1"=="--gamedir" (
    set "GAMEDIR_ARG=%~2"
) else if /I "%~1"=="-g" (
    set "GAMEDIR_ARG=%~2"
)

if defined GAMEDIR_ARG (
    call :ResolveGameDir "%GAMEDIR_ARG%" GAMEDIR
    if defined GAMEDIR (
        if not exist "%CONFIG_DIR%" mkdir "%CONFIG_DIR%"
        > "%CONFIG_FILE%" echo !GAMEDIR!
    ) else (
        echo Error: Could not find resources.cfg in "%GAMEDIR_ARG%".
        pause
        exit /b 1
    )
)

REM Check AMNESIA_GAMEDIR environment variable
if not defined GAMEDIR if defined AMNESIA_GAMEDIR (
    call :ResolveGameDir "%AMNESIA_GAMEDIR%" GAMEDIR
)

REM Check saved game directory config
if not defined GAMEDIR if exist "%CONFIG_FILE%" (
    set /p SAVED_DIR=<"%CONFIG_FILE%"
    call :ResolveGameDir "!SAVED_DIR!" GAMEDIR
)

REM Auto-detect common Windows install paths (Steam, GOG, Epic)
if not defined GAMEDIR (
    for %%D in (
        "%ProgramFiles(x86)%\Steam\steamapps\common\Amnesia The Dark Descent"
        "%ProgramFiles%\Steam\steamapps\common\Amnesia The Dark Descent"
        "C:\GOG Games\Amnesia The Dark Descent"
        "C:\GOG Games\Amnesia - The Dark Descent"
        "C:\Program Files\Epic Games\AmnesiaTheDarkDescent"
        "D:\SteamLibrary\steamapps\common\Amnesia The Dark Descent"
        "E:\SteamLibrary\steamapps\common\Amnesia The Dark Descent"
    ) do (
        if not defined GAMEDIR call :ResolveGameDir "%%~D" GAMEDIR
    )
)

REM Interactive Windows Folder Picker dialog fallback
if not defined GAMEDIR (
    for /f "usebackq delims=" %%P in (`powershell -NoProfile -STA -Command "Add-Type -AssemblyName System.Windows.Forms; $d = New-Object System.Windows.Forms.FolderBrowserDialog; $d.Description = 'Select your Amnesia: The Dark Descent folder'; if ($d.ShowDialog() -eq 'OK') { Write-Output $d.SelectedPath }"`) do (
        set "PICKED=%%P"
    )
    if defined PICKED (
        call :ResolveGameDir "!PICKED!" GAMEDIR
        if defined GAMEDIR (
            if not exist "%CONFIG_DIR%" mkdir "%CONFIG_DIR%"
            > "%CONFIG_FILE%" echo !GAMEDIR!
        ) else (
            echo Error: Selected folder does not contain resources.cfg: !PICKED!
            pause
            exit /b 1
        )
    )
)

if not defined GAMEDIR (
    echo Error: Could not locate Amnesia: The Dark Descent.
    echo Run: run_toolhub.bat --gamedir "C:\Path\To\Amnesia The Dark Descent"
    pause
    exit /b 1
)

if not exist "%GAMEDIR%\editor" (
    echo Note: "%GAMEDIR%\editor" folder was not found.
    echo The HPL2 editors require Amnesia's "editor" folder for skins and icons.
)

REM Put Amnesia's game folder on PATH so bundled HPL2 DLLs (SDL2, DevIL, Newton, OpenAL, etc.) load seamlessly
set "PATH=%GAMEDIR%;%SCRIPT_DIR%;%PATH%"
start "" /D "%GAMEDIR%" "%BIN%" -cwd
exit /b 0

:ResolveGameDir
set "%~2="
if "%~1"=="" exit /b 1
if exist "%~1\resources.cfg" (
    set "%~2=%~1"
    exit /b 0
)
if exist "%~1\game\resources.cfg" (
    set "%~2=%~1\game"
    exit /b 0
)
exit /b 1
