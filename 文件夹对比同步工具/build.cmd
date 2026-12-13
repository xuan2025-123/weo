@echo off
setlocal

REM Build script (ASCII-only to avoid cmd.exe codepage issues).
REM Requires system .NET Framework 4.8 C# compiler (native on Win10).
REM Output: a SINGLE self-contained exe, no external config / DLL needed.

set "CSC=C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not exist "%CSC%" set "CSC=C:\Windows\Microsoft.NET\Framework\v4.0.30319\csc.exe"
if not exist "%CSC%" (
    echo [ERROR] C# compiler not found.
    exit /b 1
)

cd /d "%~dp0"

echo Compiling single-file exe...
"%CSC%" /nologo /target:winexe /optimize+ ^
  /out:"FolderSyncTool.exe" ^
  /win32icon:"appicon.ico" ^
  /resource:appicon.ico,FolderSyncTool.appicon.ico ^
  /r:"System.dll" ^
  /r:"System.Core.dll" ^
  /r:"System.Drawing.dll" ^
  /r:"System.Windows.Forms.dll" ^
  "Program.cs"
if errorlevel 1 (
    echo [ERROR] Compilation failed.
    exit /b 1
)
echo [OK] Done: FolderSyncTool.exe
exit /b 0
