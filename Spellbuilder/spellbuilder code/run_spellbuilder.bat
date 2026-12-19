@echo off
setlocal
cd /d "%~dp0"

set "RAYLIB_SRC=C:\raylib\raylib\src"
set "CXX=C:\raylib\w64devkit\bin\g++.exe"
set "WINDRES=C:\raylib\w64devkit\bin\windres.exe"
set "ICON_OBJ=%TEMP%\zgliboulou-spellbuilder-%RANDOM%-%RANDOM%.o"
set "OUTPUT=%~dp0..\Zgliboulou Spellbuilder.exe"

"%WINDRES%" spellbuilder.rc -O coff -o "%ICON_OBJ%"
set "BUILD_RESULT=%errorlevel%"
if not "%BUILD_RESULT%"=="0" goto resource_failed

"%CXX%" -std=c++17 -mwindows -I"%RAYLIB_SRC%" main.cpp graph.cpp features.cpp spells.cpp spell_data.cpp icons_data.cpp pdf_export.cpp png_export.cpp "%ICON_OBJ%" -L"%RAYLIB_SRC%" -lraylib -lopengl32 -lgdi32 -lwinmm -o "%OUTPUT%"
set "BUILD_RESULT=%errorlevel%"
if exist "%ICON_OBJ%" del "%ICON_OBJ%"
if not "%BUILD_RESULT%"=="0" exit /b %BUILD_RESULT%

if /i "%~1"=="--build-only" exit /b 0

pushd "%~dp0.."
".\Zgliboulou Spellbuilder.exe"
set "RUN_RESULT=%errorlevel%"
popd
exit /b %RUN_RESULT%

:resource_failed
if exist "%ICON_OBJ%" del "%ICON_OBJ%"
exit /b %BUILD_RESULT%
