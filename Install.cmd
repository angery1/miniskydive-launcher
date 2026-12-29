@echo off
setlocal
pushd "%~dp0"
where py.exe >nul 2>&1
if errorlevel 1 (
    python -I -B setup_launcher.py --interactive
) else (
    py -3 -I -B setup_launcher.py --interactive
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
