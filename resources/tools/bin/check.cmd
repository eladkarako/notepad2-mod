@echo off
setlocal
node "%~dp0..\tools.js" check %*
exit /b %errorlevel%
