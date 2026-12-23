@echo off
setlocal
pushd "%~dp0"
if not exist build mkdir build
cl /nologo /std:c++20 /EHsc /W4 /WX /O2 /MT /LD /external:I sdk /external:W0 /Fo:build\ PlungerIndicator.cpp /link /OUT:build\plugin-plungerindicator64.dll /IMPLIB:build\PlungerIndicator.lib user32.lib gdi32.lib
set "build_status=%errorlevel%"
popd
exit /b %build_status%
