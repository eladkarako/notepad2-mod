@echo off
setlocal
node "%~dp0..\tools.js" normalize %*
exit /b %errorlevel%
