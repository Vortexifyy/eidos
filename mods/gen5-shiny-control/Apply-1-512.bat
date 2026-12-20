@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Lock-Gen5ShinyOdds.ps1" %*
if errorlevel 1 (
  echo.
  echo Update did not complete. Read the message above.
) else (
  echo.
  echo You can now launch your existing Eidos executable.
)
pause
