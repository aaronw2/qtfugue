@echo off
rem QtFugue - TinyFugue's engine with a Qt user interface
rem SPDX-License-Identifier: GPL-3.0-or-later
rem
rem Build QtFugue on Windows from cmd.exe: runs build.ps1 with the same
rem options, e.g.  build.cmd -Test   or   build.cmd -Deploy -Qt C:\Qt\6.8.3\msvc2022_64
rem See build.ps1 for all of them.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
exit /b %ERRORLEVEL%
