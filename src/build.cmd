@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set opts=/nologo /utf-8 /std:c++17 /O2 /EHsc /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /W3 /guard:cf /permissive-
set libs=advapi32.lib ole32.lib oleaut32.lib uuid.lib user32.lib crypt32.lib bcrypt.lib shlwapi.lib wtsapi32.lib secur32.lib credui.lib gdi32.lib shell32.lib
cl %opts% /MT /LD src\provider.cpp /Fe:bin\NearKeyProvider.dll /link /export:DllCanUnloadNow,PRIVATE /export:DllGetClassObject,PRIVATE /implib:provider.lib %libs% /guard:cf || exit /b 1
rc /nologo /fo ui.res src\ui.rc || exit /b 1
cl %opts% /MD /Iopencv\build\include src\main.cpp ui.res /Fe:bin\NearKey.exe /link %libs% ws2_32.lib bthprops.lib strmiids.lib powrprof.lib opencv\build\x64\vc16\lib\opencv_world4120.lib /guard:cf /SUBSYSTEM:WINDOWS || exit /b 1
cl %opts% /MT src\test.cpp /Fe:test.exe /link %libs% || exit /b 1
test.exe || exit /b 1



cl %opts% /MD /Iopencv\build\include src\testui.cpp ui.res /Fe:bin\testui.exe /link %libs% ws2_32.lib bthprops.lib strmiids.lib powrprof.lib opencv\build\x64\vc16\lib\opencv_world4120.lib /guard:cf /SUBSYSTEM:CONSOLE || exit /b 1
bin\testui.exe || exit /b 1
