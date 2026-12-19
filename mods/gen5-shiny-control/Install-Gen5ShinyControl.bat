@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Install-Gen5ShinyControl.ps1" %*
if errorlevel 1 (
  echo.
  echo Installation failed. Read the message above.
) else (
  echo.
  pause
)
