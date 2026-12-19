# Run in PowerShell with Visual Studio C++ tools and PlatformIO libraries installed.
param([switch]$LiveSamples)
$ErrorActionPreference='Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw "Visual Studio C++ not installed" }
Push-Location "$PSScriptRoot\.."
try {
  $argsList = if ($LiveSamples) { '.pio/data0.json .pio/data1.json .pio/data2.json .pio/data3.json' } else { '' }
  $command='call "'+$vs+'\VC\Auxiliary\Build\vcvars64.bat" && cl /utf-8 /EHsc /std:c++17 /nologo /Isrc /I.pio/libdeps/esp32dev/ArduinoJson/src /Fo.pio/ /Fe.pio/clocktest.exe test/clock_test.cpp src/Clock.cpp src/Parse.cpp && .pio\clocktest.exe '+$argsList
  & cmd.exe /d /c $command
  if ($LASTEXITCODE) {throw 'Clock test failed'}
} finally {Pop-Location}
