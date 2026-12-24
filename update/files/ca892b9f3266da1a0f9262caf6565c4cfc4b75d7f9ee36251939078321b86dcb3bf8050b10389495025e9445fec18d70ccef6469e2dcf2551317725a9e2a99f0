@echo off
rem Fetches one file of the Formalize store from GitHub, in the background. The Designer starts it with
rem FZ_GET_URL (the file), FZ_GET_OUT (where it goes), FZ_GET_MOST (its largest size) and FZ_GET_PROTO.
setlocal DisableDelayedExpansion
set "GET=%SystemRoot%\System32\curl.exe"
if not exist "%GET%" exit /b 90
if not defined FZ_GET_URL exit /b 2
"%GET%" -q --silent --fail --location --globoff --proto "%FZ_GET_PROTO%" --proto-redir "%FZ_GET_PROTO%" --connect-timeout 15 --retry 3 --speed-limit 1 --speed-time 60 --max-filesize %FZ_GET_MOST% --output "%FZ_GET_OUT%" "%FZ_GET_URL%"
exit /b %errorlevel%
