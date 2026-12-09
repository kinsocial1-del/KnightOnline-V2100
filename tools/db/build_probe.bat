@echo off
set VCTOOLS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC
for /d %%d in ("%VCTOOLS%\*") do set MSVCVER=%%~nxd
set SDKBIN=C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x86
set SDKINC=C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0
set SDKLIB=C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0
set CL="%VCTOOLS%\%MSVCVER%\bin\Hostx86\x86\cl.exe"
set INCS=/I"%VCTOOLS%\%MSVCVER%\include" /I"%SDKINC%\ucrt" /I"%SDKINC%\um" /I"%SDKINC%\shared" /I"%SDKINC%\winrt"
set LIBS=/LIBPATH:"%VCTOOLS%\%MSVCVER%\lib\x86" /LIBPATH:"%SDKLIB%\ucrt\x86" /LIBPATH:"%SDKLIB%\um\x86"
cd /d "%~dp0"
%CL% /nologo /EHsc /MD /O2 %INCS% odbc_bind_probe.cpp /link %LIBS% odbc32.lib user32.lib kernel32.lib /out:probe.exe %*
