@echo off
chcp 65001 >nul
search.exe < test_input.txt > test_output.txt
echo Done. Open test_output.txt to see the results.
pause
