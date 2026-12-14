@echo off
setlocal
node "%~dp0..\tools.js" build --arch=arm64 --config=release %*
exit /b %errorlevel%
