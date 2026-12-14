@echo off
setlocal
node "%~dp0..\tools.js" %*
exit /b %errorlevel%
