@echo off
cd /d "%~dp0Browser"
powershell.exe -NoProfile -Command "Start-Process -FilePath 'node.exe' -ArgumentList 'run.cjs','--open' -WorkingDirectory (Get-Location).Path -WindowStyle Hidden"
