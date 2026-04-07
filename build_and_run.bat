@echo off
set MSBUILD="C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
set SLN="c:\Users\User\Desktop\KTSK1\Builds\VisualStudio2022\KITSYNC.sln"
set TARGET_EXE="c:\Users\User\Desktop\KTSK1\Builds\VisualStudio2022\x64\Debug\KitSync.exe"

echo Building (Using x64 Compiler Toolchain to fix Heap Error)...
%MSBUILD% %SLN% -v:m -m:1 /t:Build /p:Configuration=Debug /p:Platform=x64 /p:PreferredToolArchitecture=x64
if %errorlevel% neq 0 (
    echo Build Failed!
    exit /b %errorlevel%
)

echo Build Successful! Launching...
start "" %TARGET_EXE%
