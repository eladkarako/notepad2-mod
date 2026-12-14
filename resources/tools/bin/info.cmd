@echo off
setlocal
node "%~dp0..\tools.js" info %*
exit /b %errorlevel%
