@echo off
setlocal
set ROOT=C:\dev\equalizerAPO64
set LIBSNDFILE_INCLUDE=%ROOT%\deps\libsndfile\include
set LIBSNDFILE_LIB=%ROOT%\deps\libsndfile\build\Release
set FFTW_INCLUDE=%ROOT%\deps\amd-fftw\api
set FFTW_LIB=%ROOT%\deps\amd-fftw\build\Release
set MUPARSERX_INCLUDE=%ROOT%\deps\muparserx\parser
set MUPARSERX_LIB=%ROOT%\deps\muparserx\build\Release
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
set PATH=C:\Qt\6.10.1\msvc2022_64\bin;%PATH%
cd /d %2
lrelease ..\%1\%1.pro || exit /b 1
qmake ..\%1\%1.pro -r "CONFIG+=release" || exit /b 1
nmake -f Makefile.Release || exit /b 1
