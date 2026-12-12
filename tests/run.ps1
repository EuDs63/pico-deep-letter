$ErrorActionPreference='Stop'
Set-Location "$PSScriptRoot/.."
New-Item -ItemType Directory -Path build -Force | Out-Null
& g++.exe -O2 -std=c++17 -Wall -Wextra -Isrc tests/tide_test.cpp src/tide.cpp -o build/tide_test.exe
if($LASTEXITCODE){throw 'Build failed'}
& ./build/tide_test.exe
if($LASTEXITCODE){throw 'Test failed'}
