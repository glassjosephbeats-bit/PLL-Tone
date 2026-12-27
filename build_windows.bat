@echo off
rem Requiere: Visual Studio 2022 (Desarrollo para escritorio con C++), CMake 3.22+, Git
cd /d "%~dp0"
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :error
cmake --build build --config Release --target PLLTone_VST3 PLLTone_Standalone pll_tests --parallel || goto :error
ctest --test-dir build -C Release --output-on-failure || goto :error
echo.
echo VST3: %cd%\build\PLLTone_artefacts\Release\VST3\PLL-Tone.vst3
pause
exit /b 0
:error
echo La compilacion ha fallado. Copia el primer error que aparezca arriba.
pause
exit /b 1
