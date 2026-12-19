@echo off
setlocal
cd /d "%~dp0"

set "RAYLIB_SRC=C:\raylib\raylib\src"
set "CXX=C:\raylib\w64devkit\bin\g++.exe"

"%CXX%" -std=c++17 -I"%RAYLIB_SRC%" main.cpp graph.cpp features.cpp spells.cpp spell_data.cpp icons_data.cpp pdf_export.cpp -L"%RAYLIB_SRC%" -lraylib -lopengl32 -lgdi32 -lwinmm -o dots.exe
if errorlevel 1 exit /b %errorlevel%

if /i "%~1"=="--build-only" exit /b 0

".\dots.exe"
exit /b %errorlevel%
