@echo off
setlocal
pushd "%~dp0"
if not exist "app\.venv\Scripts\python.exe" (
    echo Please run Install.cmd first.
    popd
    pause
    exit /b 1
)
echo This downloads the optional SenseVoice model from Hugging Face.
echo Review the model terms in THIRD_PARTY_NOTICES.md before continuing.
"%SystemRoot%\System32\choice.exe" /C YN /M "Download and verify the model"
if errorlevel 2 (
    popd
    exit /b 0
)
"app\.venv\Scripts\python.exe" -I -B setup_launcher.py --voice --skip-pip
set "result=%errorlevel%"
popd
pause
exit /b %result%
