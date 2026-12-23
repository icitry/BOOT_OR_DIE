param(
    [ValidateSet('DEBUG', 'RELEASE')]
    [string]$Configuration = 'RELEASE',
    [string]$Distribution = 'Ubuntu-24.04',
    [string]$Edk2Directory = '',
    [string]$OutputDirectory = 'dist'
)

$ErrorActionPreference = 'Stop'

$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$linuxRoot = & wsl.exe -d $Distribution --exec wslpath -a -u $projectRoot.Replace('\', '/')

if ($LASTEXITCODE -ne 0 -or -not $linuxRoot) {
    throw 'Cannot resolve the project path in WSL.'
}

$linuxRoot = $linuxRoot.Trim()
$buildEnvironment = @("DIST_DIR=$OutputDirectory")

if ($Edk2Directory) {
    $buildEnvironment += "EDK2_DIR=$Edk2Directory"
}

$ErrorActionPreference = 'Continue'
& wsl.exe -d $Distribution --cd $linuxRoot --exec env @buildEnvironment bash scripts/build.sh $Configuration

if ($LASTEXITCODE -ne 0) {
    throw 'Build failed. Inspect the output above.'
}
