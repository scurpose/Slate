$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force build,dist | Out-Null
$rc = @('1 24 "app.manifest"', '2 ICON "slate.ico"', '10 RCDATA "catalog.txt"', '11 RCDATA "build/icons.txt"', '12 RCDATA "Dashboard-Icons-LICENSE.txt"', '13 RCDATA "runtimes.txt"', '14 RCDATA "bootstrap.ps1"', '15 RCDATA "estimates.txt"', '16 RCDATA "detection.txt"', '#include "version.rc"')
$personal = $args -contains '-Personal'
if ($personal) {
  if (!(Test-Path -LiteralPath 'personal/profile.txt' -PathType Leaf)) {throw 'Missing personal/profile.txt'}
  $rc += '17 RCDATA "personal/profile.txt"'
}
$resourceFile = if ($personal) {'build/personal.rc'} else {'build/app.rc'}
$objectFile = if ($personal) {'build/personal.o'} else {'build/resources.o'}
$executable = if ($personal) {'build/personal.exe'} else {'build/Slate.exe'}
$map = @()
$i = 100
$usedIcons = Get-Content catalog.txt -Encoding UTF8 | Where-Object { $_.Contains('|') } | ForEach-Object { $_.Split('|')[3] } | Sort-Object -Unique
foreach($icon in $usedIcons){
  $file = Get-Item -LiteralPath "icons/$icon.png"
  $map += "$($file.BaseName)|$i"
  $rc += "$i RCDATA ""icons/$($file.Name)"""
  $i++
}
$map | Set-Content build/icons.txt -Encoding ascii
$rc | Set-Content $resourceFile -Encoding ascii
windres -I . $resourceFile -O coff -o $objectFile
if ($LASTEXITCODE) { throw 'windres failed' }
g++ -std=c++20 -O2 -Wall -Wextra -municode -mwindows -static -s main.cpp $objectFile -o $executable -lgdiplus -ldwmapi -lcomdlg32 -lwinhttp -lbcrypt -lshlwapi -lshell32 -lole32 -luuid
if ($LASTEXITCODE) { throw 'compile failed' }
if ($args -contains '-Test') {
  g++ -std=c++20 -static test.cpp $objectFile -o build/tests.exe -lwinhttp -lbcrypt -lshlwapi -lshell32 -lole32 -luuid
  if ($LASTEXITCODE) { throw 'test build failed' }
  & .\build\tests.exe
  if ($LASTEXITCODE) { throw 'tests failed' }
}

$metadata = (Get-Item -LiteralPath $executable).VersionInfo
$manifest = [xml](Get-Content -LiteralPath app.manifest -Raw)
if ($metadata.FileVersion -ne $metadata.ProductVersion -or ($metadata.FileVersion + '.0') -ne $manifest.assembly.assemblyIdentity.version) {
  throw 'Version resources and the application manifest disagree'
}
if ($personal) {
  Copy-Item -LiteralPath $executable -Destination personal/Slate.exe
  return
}
if ($args -notcontains '-Stage') {
 if(Test-Path -LiteralPath dist/Slate.exe){
    $backup='build/Slate-'+[guid]::NewGuid().ToString('N')+'.exe'
    Move-Item -LiteralPath dist/Slate.exe -Destination $backup
    try {Copy-Item -LiteralPath build/Slate.exe -Destination dist/Slate.exe}
    catch {Move-Item -LiteralPath $backup -Destination dist/Slate.exe;throw}
 } else {Copy-Item -LiteralPath build/Slate.exe -Destination dist/Slate.exe}
}
