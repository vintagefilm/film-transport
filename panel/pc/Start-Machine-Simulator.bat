@echo off
rem Double-click to run the PC stand-in for the motor board.
rem It finds the Nucleo's ST-LINK serial port by itself; close the window to stop it.
title Machine simulator
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0machine-sim.ps1" %*
echo.
echo The simulator has stopped. Is the Nucleo plugged in? Press a key to close.
pause >nul
