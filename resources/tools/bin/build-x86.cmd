@echo off
setlocal
node "%~dp0..\tools.js" build --arch=x86 --config=release %*
exit /b %errorlevel%
