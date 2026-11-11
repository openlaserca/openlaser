@echo off
rem Build OpenLaserResonance.exe (single file, no console) with PyInstaller.
rem Needs Python 3 with tkinter, plus:  python -m pip install pyserial pyinstaller
rem Part of OpenLaser. GPLv3-or-later (see LICENSE).
cd /d "%~dp0"
python -m PyInstaller --noconfirm --clean --onefile --windowed ^
  --name OpenLaserResonance ^
  --distpath dist --workpath build --specpath build ^
  olresonance_gui.py
if errorlevel 1 exit /b 1
echo Built: %~dp0dist\OpenLaserResonance.exe
