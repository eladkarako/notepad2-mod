@echo off
setlocal
node "%~dp0..\tools.js" version %*
exit /b %errorlevel%
