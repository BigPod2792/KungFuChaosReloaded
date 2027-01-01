# Makes the folder that players get: the launcher, the port's source, the patched
# toolkit's source, the build tools and recomplauncher.json. Nothing from the disc goes
# in; the check at the end makes sure.
# Usage: .\package.ps1 [-Version 0.1.0] [-Zip]
param([string]$Version = '0.1.0', [string]$Toolkit, [string]$Out, [switch]$Zip)
$ErrorActionPreference = 'Stop'
$proj = $PSScriptRoot
if (-not $Toolkit) { $Toolkit = Join-Path (Split-Path $proj) 'xboxrecomp' }
if (-not $Out) { $Out = "$proj\dist" }
$to = "$Out\KungFuChaosLauncher"
New-Item -ItemType Directory -Force $to | Out-Null
foreach ($d in 'port', 'toolkit', 'licenses') { if (Test-Path "$to\$d") { Remove-Item "$to\$d" -Recurse -Force -Confirm:$false } }

# The C# compiler that is part of Windows.
$csc = "$env:SystemRoot\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$refs = 'System', 'System.Core', 'System.Drawing', 'System.Windows.Forms', 'System.IO.Compression', 'System.IO.Compression.FileSystem' | ForEach-Object { "/r:$_.dll" }
& $csc /nologo /target:winexe /optimize+ /platform:x64 "/out:$to\Kung Fu Chaos Reloaded.exe" "/win32icon:$proj\launcher\launcher.ico" "/win32manifest:$proj\launcher\launcher.manifest" "/resource:$proj\launcher\logo.png,logo.png" "/resource:$proj\launcher\stamp.png,stamp.png" $refs "$proj\launcher\Disc.cs" "$proj\launcher\Setup.cs" "$proj\launcher\MainForm.cs"
if ($LASTEXITCODE) { throw 'the launcher does not compile' }

New-Item -ItemType Directory -Force "$to\port\src", "$to\toolkit\tools", "$to\toolkit\tests", "$to\toolkit\templates\runtime", "$to\licenses" | Out-Null
Copy-Item "$proj\recomplauncher.json" $to
Copy-Item "$proj\CMakeLists.txt", "$proj\seeds.json" "$to\port"
Copy-Item "$proj\src\*.c", "$proj\src\*.h" "$to\port\src"
New-Item -ItemType Directory "$to\port\art" | Out-Null
Copy-Item "$proj\art\pads" "$to\port\art" -Recurse
Copy-Item "$Toolkit\templates\runtime\*" "$to\toolkit\templates\runtime"     # the recompiler puts recomp_types.h beside its output
foreach ($d in 'src', 'include', 'cmake', 'LICENSES') { Copy-Item "$Toolkit\$d" "$to\toolkit" -Recurse }
Copy-Item "$Toolkit\CMakeLists.txt", "$Toolkit\LICENSE", "$Toolkit\NOTICE", "$Toolkit\CONTRIBUTORS.md" "$to\toolkit"
Copy-Item "$Toolkit\tools\__init__.py" "$to\toolkit\tools"
Copy-Item "$Toolkit\tests\d3d8_smoke" "$to\toolkit\tests" -Recurse     # src/d3d/CMakeLists.txt names it
foreach ($d in 'xbe_parser', 'disasm', 'func_id', 'abi_analysis', 'recomp') { Copy-Item "$Toolkit\tools\$d" "$to\toolkit\tools" -Recurse }
Get-ChildItem "$to\toolkit" -Recurse -Directory -Filter __pycache__ | Remove-Item -Recurse -Force -Confirm:$false
Get-ChildItem "$to\toolkit\tools" -Recurse -File -Filter 'test_*.py' | Remove-Item -Force -Confirm:$false
foreach ($n in 'README.md', 'LICENSE', 'THIRD-PARTY.md') { if (Test-Path "$proj\$n") { Copy-Item "$proj\$n" "$to\licenses" } }

# The build tools, so that setup downloads nothing. The launcher knows where they come from
# and their checksums; parts that a build never touches stay out.
if (-not (Test-Path "$to\tools\llvm\bin\clang.exe") -or -not (Test-Path "$to\tools\sdl2\lib\x64\SDL2.lib")) {
    $f = Start-Process "$to\Kung Fu Chaos Reloaded.exe" '--fetch-tools' -PassThru; $null = $f.Handle; $f.WaitForExit()
    if ($f.ExitCode) { throw 'the build tools could not be fetched' }
}
$unused = 'llvm\aarch64-w64-mingw32', 'llvm\armv7-w64-mingw32', 'llvm\i686-w64-mingw32', 'llvm\python', 'llvm\include\c++',
    'cmake\man', 'cmake\bin\cmake-gui.exe', 'cmake\bin\ctest.exe', 'cmake\bin\cpack.exe',
    'sdl2\lib\x86', 'sdl2\lib\x64\SDL2.pdb', 'sdl2\lib\x64\SDL2test.lib', 'sdl2\docs'
foreach ($n in $unused) { if (Test-Path "$to\tools\$n") { Remove-Item "$to\tools\$n" -Recurse -Force -Confirm:$false } }
Get-ChildItem "$to\tools\llvm\bin" -File | Where-Object { $_.Name -match 'lldb|clangd|clang-tidy|clang-format|libpython' } | Remove-Item -Force -Confirm:$false
[Net.ServicePointManager]::SecurityProtocol = 'Tls12'
(New-Object Net.WebClient).DownloadFile('https://raw.githubusercontent.com/ninja-build/ninja/v1.13.2/COPYING', "$to\tools\ninja\COPYING")

# A build belongs to exactly these sources.
$sums = Get-ChildItem "$to\port", "$to\toolkit" -Recurse -File | Sort-Object FullName | ForEach-Object { (Get-FileHash $_.FullName).Hash }
$sha = [Security.Cryptography.SHA256]::Create()
$id = -join ($sha.ComputeHash([Text.Encoding]::ASCII.GetBytes($sums -join '')) | Select-Object -First 6 | ForEach-Object { $_.ToString('x2') })
[IO.File]::WriteAllText("$to\port\version.txt", "$Version-$id")

$never = '.xbe', '.iso', '.group', '.level', '.streams', '.exe', '.dll', '.pdb', '.obj'
$bad = Get-ChildItem "$to\port", "$to\toolkit", "$to\licenses" -Recurse -File | Where-Object { $never -contains $_.Extension -or $_.Name -like 'recomp_0*.c' -or $_.Length -gt 5MB }
if ($bad) { throw "these must not be shipped: $($bad.FullName -join ', ')" }
if ($Zip) {
    $z = "$Out\KungFuChaos-v$Version-Windows-x64.zip"
    if (Test-Path $z) { Remove-Item $z -Confirm:$false }
    # Windows' own tar writes zip files too, with the forward slashes the format asks for.
    & "$env:SystemRoot\System32\tar.exe" -a -c -f $z -C $to 'Kung Fu Chaos Reloaded.exe' recomplauncher.json port toolkit tools licenses
    if ($LASTEXITCODE) { throw 'the zip could not be made' }
    '{0}: {1:N1} MB' -f $z, ((Get-Item $z).Length / 1MB)
}
"$to ($Version-$id)"
