@echo off
setlocal
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "BUILD=%ROOT%\build"
set "RELEASE=%ROOT%\release"
set "QT=%QTDIR%"
if not defined QT set "QT=D:\Q\qt\6.8.3\msvc2022_64"

call "D:\V\vs2022\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo Failed to initialize MSVC environment.
    exit /b 1
)

cmake -S "%ROOT%" -B "%BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_PREFIX_PATH=%QT%
if errorlevel 1 exit /b 1

cmake --build "%BUILD%"
if errorlevel 1 exit /b 1

for %%F in ("%BUILD%\*.exe") do set "EXE=%%~nxF"
if not defined EXE (
    echo Executable not found in build directory.
    exit /b 1
)

if exist "%RELEASE%" rmdir /s /q "%RELEASE%"
mkdir "%RELEASE%"
copy /y "%BUILD%\%EXE%" "%RELEASE%\%EXE%" >nul
xcopy /E /I /Y "%BUILD%\data" "%RELEASE%\data" >nul
"%QT%\bin\windeployqt.exe" --no-translations --no-system-d3d-compiler "%RELEASE%\%EXE%"

echo.
echo Release package ready: %RELEASE%
endlocal
