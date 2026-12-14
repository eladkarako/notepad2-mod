@echo off
setlocal
node "%~dp0..\tools.js" build --arch=all --config=release %*
exit /b %errorlevel%
