@echo off
chcp 65001 >nul
rem Run under VS x64 Native Tools from PowerByGPT. Outputs V5 artifacts and x64 scratch data.
setlocal
set OPT=/nologo /std:c++17 /O2 /EHsc /I"..\大作业-爱因斯坦棋" /Fo:x64\
set RULES=Shared\ai.cpp Shared\game.cpp
if not exist x64 mkdir x64
cl %OPT% V5\generate.cpp %RULES% /Fe:x64\generate5.exe || exit /b 1
x64\generate5.exe > V5\generation.txt || exit /b 1
cl %OPT% V5\refine.cpp %RULES% /Fe:x64\refine5.exe || exit /b 1
x64\refine5.exe || exit /b 1
for %%w in (32 64) do (
    cl %OPT% V5\value.cpp %RULES% /DV5_WIDTH=%%w /arch:AVX2 /fp:fast /Fe:x64\value%%w.exe || exit /b 1
    x64\value%%w.exe deep 16 x64/v5_%%w.raw > V5\val%%w.txt || exit /b 1
)
python V5/pack.py 64 || exit /b 1
cl %OPT% V5\export.cpp %RULES% /Fe:x64\export64.exe || exit /b 1
x64\export64.exe write || exit /b 1
python V5/shader.py || exit /b 1
cl %OPT% /LD V5\gpu.cpp /Fe:x64\gpu5.dll || exit /b 1
python -u V5/train.py > V5\policy.txt || exit /b 1
python V5/pack.py 64 release || exit /b 1
python V5/safe.py || exit /b 1
cl %OPT% V5\eval.cpp %RULES% /DOLD_ENGINE /Fe:x64\eval41.exe || exit /b 1
x64\eval41.exe > V5\test41.txt || exit /b 1
cl %OPT% V5\eval.cpp %RULES% /Fe:x64\eval5.exe || exit /b 1
x64\eval5.exe > V5\test5.txt || exit /b 1
for %%b in (BotzoneV5 BotzoneV5_620) do (
    cl %OPT% /I"..\Botzone入口" V5\%%b.cpp /Fe:x64\%%b.exe || exit /b 1
    python OpeningLab/verify.py x64/%%b.exe || exit /b 1
)
endlocal
