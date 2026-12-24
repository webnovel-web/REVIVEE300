@echo off
setlocal
if "%~1"=="" (
  echo Drag and drop your stock E-300 v1.5 E0129999.BIN onto this file,
  echo or run: python patch_e300_73.py ^<stock_E0129999.BIN^>
  pause
  exit /b 1
)
python "%~dp0patch_e300_73.py" "%~1" "%~dp0"
pause
