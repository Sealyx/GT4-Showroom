@echo off
setlocal
pushd "%~dp0.." || exit /b 1
set "BIN=%~dp0toolchain\bin"
set "CC=i686-w64-mingw32-clang.exe"
set "CXX=i686-w64-mingw32-clang++.exe"
set "MODE=clang"
if /i "%~1"=="gcc" (
    set "BIN=%~dp0mingw32\bin"
    set "CC=gcc.exe"
    set "CXX=g++.exe"
    set "MODE=gcc"
) else if /i not "%~1"=="clang" (
    echo Use build.cmd gcc or build.cmd clang
    goto fail
)
set "PATH=%BIN%;%SystemRoot%\System32;%SystemRoot%"
set "OUT=%~dp0build\%MODE%"
if not exist "%OUT%" mkdir "%OUT%"
if not exist "%BIN%\%CXX%" (
    echo Missing compiler at "%BIN%\%CXX%"
    goto fail
)
if not exist "%BIN%\%CC%" goto fail
"%BIN%\%CXX%" --version || goto fail
if "%MODE%"=="gcc" (
    "%BIN%\%CXX%" -dumpmachine | findstr /i /b "i686-" >nul || goto fail
    "%BIN%\%CXX%" -dM -E -x c++ NUL > "%OUT%\macros.txt" || goto fail
    findstr /c:"__clang__" "%OUT%\macros.txt" >nul && goto fail
    findstr /c:"__GNUC__" "%OUT%\macros.txt" >nul || goto fail
)
set "MH=third_party\minhook"
for %%F in (buffer hook trampoline hde\hde32) do (
    "%BIN%\%CC%" -m32 -O2 -I"%MH%\include" -c "%MH%\src\%%F.c" -o "%OUT%\%%~nF.o" || goto fail
)
set "INC=-Isrc -Ithird_party/minhook/include -Isrc/Cinematic -Isrc/Cinematic/CinematicStudio -Isrc/Dealership -Isrc/Rendering -Isrc/Rendering/NativeStudio -Isrc/SecretStuff -Isrc/TransFender -Isrc/UserInterface"
"%BIN%\%CXX%" -m32 -std=c++17 -O2 -shared -static %INC% src\GT4Showroom.cpp ^
    "%OUT%\buffer.o" "%OUT%\hook.o" "%OUT%\trampoline.o" "%OUT%\hde32.o" ^
    -ld3d9 -ld3dcompiler -lgdiplus -ldsound -lwinmm -ldxguid -lole32 -lwindowscodecs ^
    -lcomdlg32 -lshlwapi -ladvapi32 -luser32 -lgdi32 -lmfuuid -Wl,--kill-at ^
    -o "%OUT%\GT4Showroom.asi" || goto fail
echo Built "%OUT%\GT4Showroom.asi"
popd
exit /b 0
:fail
echo Build failed. See the messages above.
popd
exit /b 1
