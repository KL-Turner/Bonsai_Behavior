@echo off
rem Double-click to list every Teensy on this PC with its COM port and which one it is (A or B).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Find-Teensys.ps1"
pause
