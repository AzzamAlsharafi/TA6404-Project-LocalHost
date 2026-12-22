@echo off
setlocal EnableExtensions
cd /d "%~dp0"
chcp 65001 >nul
if not exist build mkdir build
:choose
echo Building the C++17 terminal lab...
set "SOURCES=app\main.cpp src\trie_insert.cpp src\trie_delete.cpp src\trie_query.cpp src\trie_metrics.cpp src\radix_insert.cpp src\radix_delete.cpp src\radix_query.cpp src\radix_metrics.cpp src\experiment_data.cpp src\experiment_benchmark.cpp src\experiment_analysis.cpp src\real_data_io.cpp src\real_data_wordlist.cpp"
where g++ >nul 2>nul
if not errorlevel 1 goto mingw
where cl >nul 2>nul
if not errorlevel 1 goto msvc
where cmake >nul 2>nul
if not errorlevel 1 goto cmakebuild
echo.
echo No C++ compiler was found.
echo Install a C++17 compiler, for example MinGW-w64 (g++) and add it to PATH,
echo or open a Visual Studio Developer Command Prompt and run this file.
echo No Python or internet connection is required by the program.
pause
exit /b 1
:mingw
g++ -std=c++17 -O2 -Wall -Wextra -Iinclude -Isrc %SOURCES% -o "build\local_lab.exe"
if errorlevel 1 goto fail
goto run
:msvc
cl /nologo /std:c++17 /EHsc /O2 /utf-8 /Iinclude /Isrc /Fo"build\\" /Fe"build\local_lab.exe" %SOURCES%
if errorlevel 1 goto fail
goto run
:cmakebuild
cmake -S . -B build\cmake -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto fail
cmake --build build\cmake --config Release --target local_lab --parallel 4
if errorlevel 1 goto fail
if exist "build\cmake\Release\local_lab.exe" copy /y "build\cmake\Release\local_lab.exe" "build\local_lab.exe" >nul
if not exist "build\cmake\Release\local_lab.exe" if exist "build\cmake\local_lab.exe" copy /y "build\cmake\local_lab.exe" "build\local_lab.exe" >nul
if not exist "build\local_lab.exe" goto fail
goto run
:run
echo.
"build\local_lab.exe"
set "RESULT=%ERRORLEVEL%"
echo.
pause
exit /b %RESULT%
:fail
echo.
echo Build failed. Check your compiler and the messages above.
pause
exit /b 1
