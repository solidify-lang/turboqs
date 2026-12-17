# turboQS setup for Windows.
#
# Builds the whole toolchain from our own C sources with gcc or clang
# (MinGW-w64 / LLVM-MinGW). Nothing is downloaded by this script: no
# Foundry, no solc, and no Unicorn. MSVC is not supported because the
# register VM uses pthreads.
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

$cc = $null
foreach ($name in @('gcc', 'clang')) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { $cc = $cmd.Source; break }
}
if (-not $cc) {
    Write-Host 'error: no gcc or clang found on PATH.'
    Write-Host 'Install one of:'
    Write-Host '  winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT'
    Write-Host '  winget install -e --id MartinStorsjo.LLVM-MinGW.UCRT'
    Write-Host 'or use MSYS2 mingw-w64-x86_64-gcc, then re-run this script.'
    exit 1
}
Write-Host "compiler: $cc"

$flags = @('-std=c11', '-O2', '-Wall', '-Wextra', '-s')
& $cc @flags -o turboqs.exe turboqs.c
if ($LASTEXITCODE -ne 0) { exit 1 }
& $cc @flags -o turboqs_vm.exe vm.c
if ($LASTEXITCODE -ne 0) { exit 1 }
& $cc @flags -pthread -o rvm.exe rvm.c
if ($LASTEXITCODE -ne 0) { exit 1 }
& $cc @flags -o pevm.exe pevm.c
if ($LASTEXITCODE -ne 0) { exit 1 }

$out = (& .\rvm.exe testsimple.sld) -join "`n"
if ($out -notmatch '55') {
    Write-Host "smoke: rvm unexpected output: $out"
    exit 1
}
Write-Host 'smoke: rvm fib(10) = 55 OK'

& .\turboqs.exe hello.sld -o "$env:TEMP\turboqs-hello.out"
if ($LASTEXITCODE -ne 0) { exit 1 }
Write-Host 'smoke: turboqs Mach-O output OK'

& .\pevm.exe hello2.sld -o "$env:TEMP\turboqs-hello2.exe"
if ($LASTEXITCODE -ne 0) { exit 1 }
Write-Host 'smoke: pevm PE output OK'

Write-Host ''
Write-Host 'Done. Binaries: .\turboqs.exe .\turboqs_vm.exe .\rvm.exe .\pevm.exe'
Write-Host 'Run a Solidify program:  .\rvm.exe yourfile.sld'
Write-Host 'Compile to macOS Mach-O: .\turboqs.exe prog.sld -o prog.out'
Write-Host 'Compile to Windows PE:   .\pevm.exe prog.sld -o prog.exe'
