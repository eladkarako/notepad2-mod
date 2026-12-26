@echo off
setlocal
node "%~dp0..\tools.js" build --arch=all %*
exit /b %errorlevel%
