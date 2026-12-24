@echo off
setlocal
set ROOT=C:\dev\equalizerAPO64
set LIBSNDFILE_INCLUDE=%ROOT%\deps\libsndfile\include
set LIBSNDFILE_LIB=%ROOT%\deps\libsndfile\buildARM64\Release
set FFTW_INCLUDE=%ROOT%\deps\amd-fftw\api
set FFTW_LIB=%ROOT%\deps\amd-fftw\buildARM64\Release
set MUPARSERX_INCLUDE=%ROOT%\deps\muparserx\parser
set MUPARSERX_LIB=%ROOT%\deps\muparserx\buildARM64\Release
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64_arm64 >nul
set PATH=C:\Qt\6.10.1\host-bin;%PATH%
cd /d %2
qmake ..\%1\%1.pro -r "CONFIG+=release" "QT_ARCH=arm64" "QMAKE_UIC=C:/Qt/6.10.1/host-bin/uic.exe" "QMAKE_MOC=C:/Qt/6.10.1/host-bin/moc.exe" "QMAKE_RCC=C:/Qt/6.10.1/host-bin/rcc.exe" "QMAKE_LRELEASE=C:/Qt/6.10.1/host-bin/lrelease.exe" "QMAKE_LUPDATE=C:/Qt/6.10.1/host-bin/lupdate.exe" || exit /b 1
nmake -f Makefile.Release || exit /b 1
