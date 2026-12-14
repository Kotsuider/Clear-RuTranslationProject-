@echo off
cd /d "%~dp0.."
python "%~dp0translate_tool.py" inject-md
echo.
pause
