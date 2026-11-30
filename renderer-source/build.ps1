param([Parameter(Mandatory=$true)][string]$Toolchain)
$ErrorActionPreference='Stop'
$SourceRoot=$PSScriptRoot
$BuildPath=Join-Path $SourceRoot 'build'
New-Item -ItemType Directory -Path $BuildPath -Force | Out-Null
$env:PATH=$Toolchain+[IO.Path]::PathSeparator+$env:PATH
$objects=@()
foreach($coreName in @('emu2149','emu2413','emu2212')) {
 $coreSource=Join-Path $SourceRoot "vendor\$coreName\$coreName.c"
 $objectPath=Join-Path $BuildPath "$coreName.o"
 & (Join-Path $Toolchain 'x86_64-w64-mingw32-clang.exe') -O2 -Wall -Wextra "-ffile-prefix-map=$SourceRoot=SOURCE" -c $coreSource -o $objectPath
 if($LASTEXITCODE -ne 0){throw 'Core compilation failed'}
 $objects+=$objectPath
}
$includeFlags=@()
foreach($coreName in @('emu2149','emu2413','emu2212')) { $includeFlags+=('-I'+(Join-Path $SourceRoot "vendor\$coreName")) }
& (Join-Path $Toolchain 'x86_64-w64-mingw32-clang++.exe') -std=c++17 -O2 -Wall -Wextra -municode -static '-Wl,--no-insert-timestamp' "-ffile-prefix-map=$SourceRoot=SOURCE" (Join-Path $SourceRoot 'src\msxvgm2wav.cpp') @objects @includeFlags -o (Join-Path $BuildPath 'msxvgm2wav.exe')
if($LASTEXITCODE -ne 0){throw 'Renderer link failed'}
Get-FileHash -LiteralPath (Join-Path $BuildPath 'msxvgm2wav.exe') -Algorithm SHA256
