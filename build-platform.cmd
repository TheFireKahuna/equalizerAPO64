@echo off
setlocal
set ROOT=C:\dev\equalizerAPO64
set SUFFIX=%~2
set LIB=%ROOT%\deps\libsndfile\build%SUFFIX%\Release;%ROOT%\deps\muparserx\build%SUFFIX%\Release;%ROOT%\deps\amd-fftw\build%SUFFIX%\Release;%LIB%
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=%3 >nul
cd /d %ROOT%
echo === Common.vcxproj ===
"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" Common.vcxproj /p:Configuration=Release /p:Platform=%1 /p:PlatformToolset=v143 /m /v:minimal /nologo /t:rebuild /p:OutDir=%ROOT%\%1\Release\ ^
  /p:LIBSNDFILE_INCLUDE=%ROOT%\deps\libsndfile\include ^
  /p:LIBSNDFILE_LIB=%ROOT%\deps\libsndfile\build%SUFFIX%\Release ^
  /p:FFTW_INCLUDE=%ROOT%\deps\amd-fftw\api ^
  /p:FFTW_LIB=%ROOT%\deps\amd-fftw\build%SUFFIX%\Release ^
  /p:MUPARSERX_INCLUDE=%ROOT%\deps\muparserx\parser ^
  /p:MUPARSERX_LIB=%ROOT%\deps\muparserx\build%SUFFIX%\Release ^
  /p:TCLAP_ROOT=%ROOT%\deps\tclap
if errorlevel 1 exit /b 1
for %%P in ("EqualizerAPO\EqualizerAPO.vcxproj" "Benchmark\Benchmark.vcxproj" "VoicemeeterClient\VoicemeeterClient.vcxproj") do (
  echo === %%P ===
  "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" %%P /p:Configuration=Release /p:Platform=%1 /p:PlatformToolset=v143 /m /v:minimal /nologo /t:rebuild ^
    /p:LIBSNDFILE_INCLUDE=%ROOT%\deps\libsndfile\include ^
    /p:LIBSNDFILE_LIB=%ROOT%\deps\libsndfile\build%SUFFIX%\Release ^
    /p:FFTW_INCLUDE=%ROOT%\deps\amd-fftw\api ^
    /p:FFTW_LIB=%ROOT%\deps\amd-fftw\build%SUFFIX%\Release ^
    /p:MUPARSERX_INCLUDE=%ROOT%\deps\muparserx\parser ^
    /p:MUPARSERX_LIB=%ROOT%\deps\muparserx\build%SUFFIX%\Release ^
    /p:TCLAP_ROOT=%ROOT%\deps\tclap
  if errorlevel 1 exit /b 1
)
