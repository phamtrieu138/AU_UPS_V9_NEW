@echo off
rem Phan mem doc / xoa / phan tich log loi UPS V9
cd /d "%~dp0"
python -c "import serial" 2>nul || (
    echo Dang cai pyserial...
    python -m pip install pyserial
)
start "" pythonw ups_log_gui.py
