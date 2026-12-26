$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$aliasPath = Join-Path $env:LOCALAPPDATA 'Microsoft\WindowsApps\winget.exe'
function Test-SlateWinGet {
    if (Test-Path -LiteralPath $aliasPath) {
        try {
            $null = & $aliasPath --version
            return ($LASTEXITCODE -eq 0)
        } catch {}
    }
    return $false
}
if (Test-SlateWinGet) { exit 0 }
try {
    Add-AppxPackage -RegisterByFamilyName -MainPackage Microsoft.DesktopAppInstaller_8wekyb3d8bbwe
} catch { Write-Output $_.Exception.Message }
if (Test-SlateWinGet) { exit 0 }
$existing = Get-AppxPackage -Name Microsoft.DesktopAppInstaller | Select-Object -First 1
if ($existing) {
    try { Add-AppxPackage -Register (Join-Path $existing.InstallLocation 'AppxManifest.xml') -DisableDevelopmentMode }
    catch { Write-Output $_.Exception.Message }
    if (Test-SlateWinGet) { exit 0 }
}
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$root = Join-Path ([IO.Path]::GetTempPath()) ('Slate-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $root
$source = 'https://github.com/microsoft/winget-cli/releases/latest/download/'
$deps = Join-Path $root 'appxdeps.zip'
$main = Join-Path $root 'Microsoft.DesktopAppInstaller_8wekyb3d8bbwe.msixbundle'
try {
    Invoke-WebRequest -UseBasicParsing -Uri ($source+'DesktopAppInstaller_Dependencies.zip') -OutFile $deps -TimeoutSec 360
    Invoke-WebRequest -UseBasicParsing -Uri ($source+'Microsoft.DesktopAppInstaller_8wekyb3d8bbwe.msixbundle') -OutFile $main -TimeoutSec 480
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $depList = @()
    $zip = [IO.Compression.ZipFile]::OpenRead($deps)
    try {
        foreach($entry in $zip.Entries) {
            if ($entry.FullName -notmatch '^x64/Microsoft\.(VCLibs|WindowsAppRuntime|UI\.Xaml)[.a-zA-Z0-9_-]+\.(msix|appx)$') {continue}
            $target = Join-Path $root $entry.Name
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,$target)
            $depList += $target
        }
    } finally { $zip.Dispose() }
    if (!$depList.Count) { throw 'Missing x64 dependencies' }
    foreach($file in @($main)+$depList) {
        $signature = Get-AuthenticodeSignature -LiteralPath $file
        if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch '(^|, )O=Microsoft Corporation(,|$)') {
            throw ('Unverified Microsoft package: ' + [IO.Path]::GetFileName($file))
        }
    }
    Add-AppxPackage -Path $main -DependencyPath $depList
    for($n=0; $n -lt 10; $n++) {
        if (Test-SlateWinGet) {exit 0}
        Start-Sleep -Milliseconds 500
    }
    throw 'App Installer is installed but the WinGet alias is not available'
} finally {
    $expected = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\')
    if ((Split-Path -Parent $root).TrimEnd('\') -eq $expected -and (Split-Path -Leaf $root) -match '^Slate-[a-f0-9]{32}$') {
        Get-ChildItem -LiteralPath $root -File | ForEach-Object {Remove-Item -LiteralPath $_.FullName -ErrorAction SilentlyContinue}
        Remove-Item -LiteralPath $root -ErrorAction SilentlyContinue
    }
}
