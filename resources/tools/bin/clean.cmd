@echo off
setlocal
node "%~dp0..\tools.js" clean %*
exit /b %errorlevel%
