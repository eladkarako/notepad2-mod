@echo off
setlocal
node "%~dp0..\tools.js" rebuild %*
exit /b %errorlevel%
