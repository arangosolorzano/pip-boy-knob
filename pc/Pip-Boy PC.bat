@echo off
title Pip-Boy knob
python "%~dp0pipboy_pc.py"
if errorlevel 1 pause
