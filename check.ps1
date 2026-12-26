$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
g++ -std=c++20 -static mock.cpp -o build/mock.exe
if ($LASTEXITCODE) {throw 'mock build failed'}
g++ -std=c++20 -DUI_TEST -municode -mwindows -static main.cpp build/resources.o -o build/check.exe -lgdiplus -ldwmapi -lcomdlg32 -lwinhttp -lbcrypt -lshlwapi -lshell32 -lole32 -luuid
if ($LASTEXITCODE) {throw 'test build failed'}
$job=Start-Process -FilePath .\build\check.exe -WindowStyle Hidden -PassThru -Wait
"UI test result $($job.ExitCode)"
if ($job.ExitCode) {throw 'test failed'}
