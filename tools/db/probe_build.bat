@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0"
cl /nologo /EHsc /MD /O2 odbc_bind_probe.cpp /link odbc32.lib /out:probe.exe
