@echo off
setlocal
pushd "%~dp0"
set "launcher=%SystemRoot%\py.exe"
if not exist "%launcher%" set "launcher=%LocalAppData%\Programs\Python\Launcher\py.exe"
if exist "%launcher%" (
    "%launcher%" -3 -I -B setup_launcher.py --interactive
) else (
    "%SystemRoot%\System32\where.exe" py.exe >nul 2>&1
    if errorlevel 1 (
        python -I -B setup_launcher.py --interactive
    ) else (
        py -3 -I -B setup_launcher.py --interactive
    )
)
if errorlevel 1 (
    echo Setup did not complete. See the instructions above.
    popd
    pause
    exit /b 1
)
popd
start "" "%~dp0MiniSkydive.exe"
exit /b 0
