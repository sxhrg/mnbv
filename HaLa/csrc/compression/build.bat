@echo off
REM HaLa Model Compression Module Build Script for Windows

setlocal enabledelayedexpansion

echo ==================================
echo Building HaLa Compression Module
echo ==================================
echo.

set "SCRIPT_DIR=%~dp0"
set "BUILD_DIR=%SCRIPT_DIR%build"
set "BUILD_TYPE=Release"
set "CLEAN_BUILD=0"
set "RUN_TESTS=0"

:parse_args
if "%~1"=="" goto end_parse_args
if /i "%~1"=="--debug" (
    set "BUILD_TYPE=Debug"
    shift
    goto parse_args
)
if /i "%~1"=="--clean" (
    set "CLEAN_BUILD=1"
    shift
    goto parse_args
)
if /i "%~1"=="--test" (
    set "RUN_TESTS=1"
    shift
    goto parse_args
)
if /i "%~1"=="--help" (
    echo Usage: %~nx0 [OPTIONS]
    echo.
    echo Options:
    echo   --debug     Build in Debug mode (default: Release^)
    echo   --clean     Clean build directory before building
    echo   --test      Run tests after building
    echo   --help      Show this help message
    exit /b 0
)
echo Unknown option: %~1
exit /b 1

:end_parse_args

REM Clean build directory if requested
if "%CLEAN_BUILD%"=="1" (
    echo Cleaning build directory...
    if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
)

REM Create build directory
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cd /d "%BUILD_DIR%"

REM Configure
echo Configuring CMake...
cmake .. -DCMAKE_BUILD_TYPE=%BUILD_TYPE%
if errorlevel 1 (
    echo CMake configuration failed!
    exit /b 1
)

REM Build
echo Building...
cmake --build . --config %BUILD_TYPE%
if errorlevel 1 (
    echo Build failed!
    exit /b 1
)

REM Run tests if requested
if "%RUN_TESTS%"=="1" (
    echo Running tests...
    if exist "test_compression.exe" (
        test_compression.exe
    ) else if exist "%BUILD_TYPE%\test_compression.exe" (
        "%BUILD_TYPE%\test_compression.exe"
    ) else (
        echo Test executable not found
        exit /b 1
    )
)

echo.
echo Build completed successfully!
echo.
echo Executable location: %BUILD_DIR%\test_compression.exe
echo.
echo To run tests:
echo   cd %BUILD_DIR%
echo   test_compression.exe
echo.

endlocal
