@echo off
cd /d "%~dp0"
echo Starting Night Spices Website...
echo Keep this window open while using the website.
python -c "import sys; sys.exit(0 if sys.version_info[0]>=3 else 1)" >nul 2>nul
if %errorlevel%==0 (
    python server.py
    goto :done
)
py -3 --version >nul 2>nul
if %errorlevel%==0 (
    py -3 server.py
    goto :done
)
python3 -c "import sys; sys.exit(0 if sys.version_info[0]>=3 else 1)" >nul 2>nul
if %errorlevel%==0 (
    python3 server.py
    goto :done
)
echo Error: Python 3 was not found. Please install Python 3 from https://www.python.org/
:done
pause
