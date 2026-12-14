@echo off
setlocal
node "%~dp0..\tools.js" test %*
exit /b %errorlevel%
