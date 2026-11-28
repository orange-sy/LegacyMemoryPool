param([string]$ToolDir="$env:USERPROFILE/.platformio/packages/toolchain-xtensa-esp32s3/bin")
$ErrorActionPreference='Stop'
$base=(Resolve-Path "$PSScriptRoot/..").Path
$dest=New-Item -ItemType Directory -Force "$PSScriptRoot/pool/modules"
$sources=@(Get-ChildItem "$base/firmware/core/*.cpp" | ForEach-Object FullName)
# The three users of the generated ROM catalog share a single linked copy of its immutable tables.
& "$ToolDir/xtensa-esp32s3-elf-g++.exe" -DHQ_SD_POPUP -DNDEBUG -std=c++11 -Os -flto -fmerge-all-constants -ffunction-sections -fdata-sections -mlongcalls -fPIC -fno-exceptions -fno-rtti -fno-builtin -fvisibility=hidden -nostdlib -nostartfiles -shared "-Wl,--gc-sections,-u,memset,-u,memcpy" "-I$base/firmware/host/include" "-I$base/firmware/core" "$base/firmware/host/host.cpp" "$base/firmware/host/status_page.cpp" "$base/firmware/host/vendor/qrcodegen/qrcodegen.c" "$PSScriptRoot/runtime.cpp" @sources -lgcc -o "$dest/pool.so"
if($LASTEXITCODE){throw 'Module compile failed'}
& "$ToolDir/xtensa-esp32s3-elf-strip.exe" --strip-unneeded "$dest/pool.so"
if($LASTEXITCODE){throw 'Module strip failed'}
$undefinedSymbols=& "$ToolDir/xtensa-esp32s3-elf-nm.exe" -D -u "$dest/pool.so"
if($LASTEXITCODE){throw 'Module symbol scan failed'}
if($undefinedSymbols){throw "Module contains unresolved symbols`n$($undefinedSymbols -join "`n")"}

$licenseDir=New-Item -ItemType Directory -Force "$PSScriptRoot/pool/licenses"
foreach($name in @('FONT-LICENSE.txt','POPUP-FONT-LICENSE.txt','QRCODE-LICENSE.txt')){
    Copy-Item -LiteralPath "$base/assets/$name" -Destination $licenseDir.FullName -Force
}
& python "$base/tools/package_release.py"
if ($LASTEXITCODE) { throw 'Release packaging failed' }

