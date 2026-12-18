@echo off
setlocal
cd /d "%~dp0"
python build.py || exit /b 1
call C:\tmp\VSBuildTools\VC\Auxiliary\Build\vcvars32.bat || exit /b 1
cl /nologo /std:c++17 /O2 /MT /EHsc /W4 test.cpp || exit /b 1
test.exe || exit /b 1
