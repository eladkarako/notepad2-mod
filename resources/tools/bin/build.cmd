@echo off
setlocal
node "%~dp0..\tools.js" build %*
exit /b %errorlevel%
