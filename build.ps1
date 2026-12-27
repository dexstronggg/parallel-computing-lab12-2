param([string]$Sdk = ".sdk\Library")
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
New-Item -ItemType Directory -Force build | Out-Null
foreach ($name in 'hybrid','mpi') {
    $flags = if ($name -eq 'hybrid') { '/openmp' } else { '/wd4068' }
    cl.exe /nologo /O2 /EHsc /std:c++17 /MD /utf-8 $flags "/I$Sdk\include" "src\main.cpp" "/Fobuild\$name.obj" "/Febuild\$name.exe" /link "/LIBPATH:$Sdk\lib" impi.lib
    if ($LASTEXITCODE) { throw "Build $name" }
}
