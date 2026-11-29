@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set PATH=C:\Qt\6.9.1\msvc2022_64\bin;C:\Qt\Tools\QtCreator\bin\jom;%PATH%
cd /d D:\Src\NewApp8\MV\MarkdownRender
C:\Qt\6.9.1\msvc2022_64\bin\qmake.exe MarkdownRender.pro -spec win32-msvc > md_build_log.txt 2>&1
jom.exe -j8 >> md_build_log.txt 2>&1
echo MD_JOM_EXIT=%ERRORLEVEL%
cd /d D:\Src\NewApp8\MV\MVAIChat
C:\Qt\6.9.1\msvc2022_64\bin\qmake.exe MVAIChat.pro -spec win32-msvc > build_log.txt 2>&1
jom.exe -j8 >> build_log.txt 2>&1
echo JOM_EXIT=%ERRORLEVEL%
