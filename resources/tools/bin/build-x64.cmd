@echo off
setlocal
node "%~dp0..\tools.js" build --arch=x64 --config=release %*
exit /b %errorlevel%
