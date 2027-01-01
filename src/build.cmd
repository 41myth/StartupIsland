@echo off
setlocal
cd /d "%~dp0"
where zig.exe >nul 2>&1 || (echo Install Zig 0.13.0 and add it to PATH. & exit /b 1)
zig rc /fo island.res island.rc || exit /b 1
zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -municode -Wl,--subsystem,windows -s -o ..\StartupIsland.exe main.cpp island.res -luser32 -lgdi32 -lgdiplus -lshell32 -ladvapi32 -lpdh -liphlpapi -lws2_32 -lole32 -loleaut32 -luuid -lcomctl32 -lshcore -lcomdlg32 -ldwmapi -luxtheme -lwinmm || exit /b 1
echo Built StartupIsland.exe
