@echo off
setlocal
pushd "%~dp0"
set "launcher=%SystemRoot%\py.exe"
if not exist "%launcher%" set "launcher=%LocalAppData%\Programs\Python\Launcher\py.exe"
if exist "%launcher%" (
    "%launcher%" -3 -I -B -S bin\update_center.py recover-folder
) else (
    "%SystemRoot%\System32\where.exe" py.exe >nul 2>&1
    if errorlevel 1 (
        python -I -B -S bin\update_center.py recover-folder
    ) else (
        py -3 -I -B -S bin\update_center.py recover-folder
    )
)
set "result=%errorlevel%"
popd
pause
exit /b %result%
