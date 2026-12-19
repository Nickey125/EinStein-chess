# Build steps in a VS 2022 x64 developer shell, run from PowerByGPT.
# To resume an existing campaign keep the same executable files.
$ErrorActionPreference='Stop'
if(!(Test-Path x64)){ New-Item -ItemType Directory x64 | Out-Null }
python pack.py --v32
if($LASTEXITCODE){throw 'Packaging failed'}
python instrument.py
if($LASTEXITCODE){throw 'Instrumentation failed'}
foreach($name in 'coldV31','coldV32','BotzoneV31','BotzoneV32'){
    $source=if($name.StartsWith('cold')){"x64\$name.cpp"}else{"$name.cpp"}
    cl.exe /nologo /std:c++17 /O2 /EHsc /I"..\Botzone入口" $source "/Fo:x64\$name.obj" "/Fe:x64\$name.exe"
    if($LASTEXITCODE){throw "Build failed for $name"}
}
