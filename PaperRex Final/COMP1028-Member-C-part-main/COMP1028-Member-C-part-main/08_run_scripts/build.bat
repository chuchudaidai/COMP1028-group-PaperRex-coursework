@echo off
gcc -std=c11 -Wall -Wextra -O2 -I. -Ithird_party main.c index.c search.c collection.c third_party\document.c -o search.exe -lm
if errorlevel 1 (
  echo Build FAILED
) else (
  echo Build OK. Now double-click run.bat
)
pause
