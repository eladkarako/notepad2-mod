@echo off
setlocal
node "%~dp0..\tools.js" lexlink %*
exit /b %errorlevel%
