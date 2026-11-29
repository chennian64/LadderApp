@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set PATH=C:\Qt\6.9.1\msvc2022_64\bin;C:\Qt\Tools\QtCreator\bin\jom;%PATH%
cd /d D:\Src\NewApp8\MV\MVUtilAI
C:\Qt\6.9.1\msvc2022_64\bin\qmake.exe MVUtilAI.pro -spec win32-msvc > mvaiai_build_log.txt 2>&1
jom.exe -j8 >> mvaiai_build_log.txt 2>&1
echo UTILAI_JOM_EXIT=%ERRORLEVEL%
