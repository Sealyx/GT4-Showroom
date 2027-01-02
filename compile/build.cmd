@echo off
setlocal
pushd "%~dp0.." || goto missing
set "BIN=%~dp0toolchain\bin"
set "CC=i686-w64-mingw32-clang.exe"
set "CXX=i686-w64-mingw32-clang++.exe"
set "PATH=%BIN%;%SystemRoot%\System32;%SystemRoot%"
set "OUT=%~dp0build\clang"
if not exist "%OUT%" mkdir "%OUT%" || goto fail
if not exist "%BIN%\%CXX%" (
    echo Missing compiler at "%BIN%\%CXX%"
    goto fail
)
if not exist "%BIN%\%CC%" (
    echo Missing compiler at "%BIN%\%CC%"
    goto fail
)
echo Building GT4 Showroom for 32-bit GTA San Andreas...
"%BIN%\%CXX%" --version || goto fail
set "MH=third_party\minhook"
for %%F in (buffer hook trampoline hde\hde32) do (
    "%BIN%\%CC%" -m32 -O2 -I"%MH%\include" -c "%MH%\src\%%F.c" -o "%OUT%\%%~nF.o" || goto fail
)
set "INC=-Isrc -Ithird_party/minhook/include -Isrc/Cinematic -Isrc/Cinematic/CinematicStudio -Isrc/Dealership -Isrc/Rendering -Isrc/Rendering/NativeStudio -Isrc/SecretStuff -Isrc/TransFender -Isrc/UserInterface"
"%BIN%\%CXX%" -m32 -std=c++17 -O2 -shared -static %INC% src\GT4Showroom.cpp ^
    "%OUT%\buffer.o" "%OUT%\hook.o" "%OUT%\trampoline.o" "%OUT%\hde32.o" ^
    -ld3d9 -ld3dcompiler -lgdiplus -ldsound -lwinmm -ldxguid -lole32 -lmfplat -lmfreadwrite -lwindowscodecs ^
    -lcomdlg32 -lshlwapi -ladvapi32 -luser32 -lgdi32 -lmfuuid -Wl,--kill-at ^
    -o "%OUT%\GT4Showroom.asi" || goto fail
echo.
echo Build successful. Your ASI is here:
echo "%OUT%\GT4Showroom.asi"
popd
pause
exit /b 0

:fail
popd
echo Build failed. See the messages above.
pause
exit /b 1

:missing
echo Could not open the GT4 Showroom project folder.
pause
exit /b 1
