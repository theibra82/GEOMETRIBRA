param([ValidateSet("build","check","clean","run")][string]$Target = "check")
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
$oldPath = $env:Path
try {
    foreach ($pattern in '.tools/xpack-arm-none-eabi-gcc-*/bin', '.tools/xpack-windows-build-tools-*/bin') {
        $bin = Get-Item -Path $pattern -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($bin) { $env:Path = $bin.FullName + ';' + $env:Path }
    }
    & make.exe $Target
    if ($LASTEXITCODE -ne 0) { throw "Echec de make $Target" }
} finally {
    $env:Path = $oldPath
    Pop-Location
}
