@echo off
REM HaLa Windows构建脚本

setlocal enabledelayedexpansion

set "SCRIPT_DIR=%~dp0"
set "PROJECT_ROOT=%SCRIPT_DIR%.."
set "BUILD_DIR=%PROJECT_ROOT%\build"
set "INSTALL_DIR=%PROJECT_ROOT%\install"

REM 默认配置
if not defined BUILD_TYPE set BUILD_TYPE=Release
if not defined BUILD_TESTS set BUILD_TESTS=ON
if not defined BUILD_PYTHON set BUILD_PYTHON=ON
if not defined BUILD_RUST set BUILD_RUST=ON
if not defined BUILD_ZIG set BUILD_ZIG=OFF
if not defined PARALLEL_JOBS set PARALLEL_JOBS=%NUMBER_OF_PROCESSORS%

echo === HaLa Windows Build Script ===
echo Build Type: %BUILD_TYPE%
echo Build Tests: %BUILD_TESTS%
echo Build Python: %BUILD_PYTHON%
echo Build Rust: %BUILD_RUST%
echo Parallel Jobs: %PARALLEL_JOBS%
echo.

REM 检查依赖
:check_dependencies
echo Checking dependencies...

where cmake >nul 2>&1
if %errorlevel% neq 0 (
    echo Error: cmake not found. Please install CMake.
    exit /b 1
)

where cl >nul 2>&1
if %errorlevel% equ 0 (
    set "GENERATOR=Visual Studio 17 2022"
    set "GENERATOR_PLATFORM=-A x64"
    goto :deps_ok
)

where gcc >nul 2>&1
if %errorlevel% equ 0 (
    where ninja >nul 2>&1
    if %errorlevel% equ 0 (
        set "GENERATOR=Ninja"
        set "GENERATOR_PLATFORM="
    ) else (
        set "GENERATOR=MinGW Makefiles"
        set "GENERATOR_PLATFORM="
    )
    goto :deps_ok
)

echo Error: No compiler found. Please install Visual Studio or MinGW.
exit /b 1

:deps_ok
if "%BUILD_RUST%"=="ON" (
    where cargo >nul 2>&1
    if %errorlevel% neq 0 (
        echo Warning: cargo not found. Rust modules will be disabled.
        set BUILD_RUST=OFF
    )
)

if "%BUILD_ZIG%"=="ON" (
    where zig >nul 2>&1
    if %errorlevel% neq 0 (
        echo Warning: zig not found. Zig modules will be disabled.
        set BUILD_ZIG=OFF
    )
)

echo Dependencies check passed.
echo.

REM 配置构建
:configure
if "%1"=="configure" goto :do_configure
if "%1"=="all" goto :do_configure
if "%1"=="" goto :do_configure
goto :skip_configure

:do_configure
echo Configuring build...

if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

cmake -S "%PROJECT_ROOT%" -B "%BUILD_DIR%" ^
    -G "%GENERATOR%" %GENERATOR_PLATFORM% ^
    -DCMAKE_BUILD_TYPE=%BUILD_TYPE% ^
    -DCMAKE_INSTALL_PREFIX="%INSTALL_DIR%" ^
    -DHALA_BUILD_TESTS=%BUILD_TESTS% ^
    -DHALA_BUILD_PYTHON=%BUILD_PYTHON% ^
    -DHALA_BUILD_RUST=%BUILD_RUST% ^
    -DHALA_BUILD_ZIG=%BUILD_ZIG% ^
    -DHALA_BUILD_SHARED=ON ^
    -DHALA_ENABLE_AVX2=ON

if %errorlevel% neq 0 (
    echo Configuration failed.
    exit /b 1
)

echo Configuration complete.
echo.

:skip_configure

REM 编译
:build
if "%1"=="build" goto :do_build
if "%1"=="all" goto :do_build
if "%1"=="" goto :do_build
goto :skip_build

:do_build
echo Building...

cmake --build "%BUILD_DIR%" ^
    --config %BUILD_TYPE% ^
    --parallel %PARALLEL_JOBS%

if %errorlevel% neq 0 (
    echo Build failed.
    exit /b 1
)

echo Build complete.
echo.

:skip_build

REM 运行测试
:test
if "%1"=="test" goto :do_test
if "%1"=="all" goto :do_test
if "%1"=="" goto :do_test
goto :skip_test

:do_test
if "%BUILD_TESTS%"=="ON" (
    echo Running tests...

    ctest --test-dir "%BUILD_DIR%" ^
        --build-config %BUILD_TYPE% ^
        --output-on-failure ^
        --parallel %PARALLEL_JOBS%

    if %errorlevel% neq 0 (
        echo Tests failed.
        exit /b 1
    )

    echo Tests complete.
    echo.
)

:skip_test

REM 安装
:install
if "%1"=="install" goto :do_install
if "%1"=="all" goto :do_install
goto :skip_install

:do_install
echo Installing...

cmake --install "%BUILD_DIR%" ^
    --config %BUILD_TYPE%

if %errorlevel% neq 0 (
    echo Installation failed.
    exit /b 1
)

echo Installation complete.
echo.

:skip_install

REM 打包
:package
if "%1"=="package" goto :do_package
goto :skip_package

:do_package
echo Creating package...

cd /d "%INSTALL_DIR%"
powershell -Command "Compress-Archive -Path * -DestinationPath '%PROJECT_ROOT%\hala-windows-x64.zip' -Force"

echo Package created: hala-windows-x64.zip
echo.

:skip_package

REM 清理
:clean
if "%1"=="clean" goto :do_clean
goto :skip_clean

:do_clean
echo Cleaning build artifacts...

if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
if exist "%INSTALL_DIR%" rmdir /s /q "%INSTALL_DIR%"

echo Clean complete.
echo.

:skip_clean

REM 显示帮助
if "%1"=="help" (
    echo Usage: build-windows.bat [command]
    echo.
    echo Commands:
    echo   check      - Check dependencies
    echo   configure  - Configure build
    echo   build      - Build project
    echo   test       - Run tests
    echo   install    - Install project
    echo   package    - Create package
    echo   clean      - Clean build artifacts
    echo   all        - Run all steps (default)
    echo   help       - Show this help
    exit /b 0
)

if "%1"=="" goto :end
if "%1"=="all" goto :end
if "%1"=="check" goto :end
if "%1"=="configure" goto :end
if "%1"=="build" goto :end
if "%1"=="test" goto :end
if "%1"=="install" goto :end
if "%1"=="package" goto :end
if "%1"=="clean" goto :end

echo Unknown command: %1
echo Run "build-windows.bat help" for usage information.
exit /b 1

:end
echo Build script completed successfully!
exit /b 0
