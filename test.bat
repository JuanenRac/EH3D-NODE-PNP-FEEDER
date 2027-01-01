@echo off
rem Runs the host tests and the tests of the tools; it never changes the version. Set NOPAUSE=1 to run it from another script.
cd /d "%~dp0"
set CODE=0
cmake -S tests -B build\host || goto :failed
cmake --build build\host || goto :failed
ctest --test-dir build\host --output-on-failure || goto :failed
python -I -m unittest discover -s tools -p "test_*.py" || goto :failed
goto :end
:failed
set CODE=1
:end
echo.
if not defined NOPAUSE pause
exit /b %CODE%
