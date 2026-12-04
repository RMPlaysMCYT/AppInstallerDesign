param(
    [Parameter(Mandatory = $true)]
    [string]$Config
)

$ErrorActionPreference = "Stop"

$Root = Split-Path $PSScriptRoot -Parent
$App = Get-Content $Config -Raw | ConvertFrom-Json
$Project = $App.build.projectPath

$Staging = Join-Path $Root "staging\$($App.productId)"

Push-Location $Project

try {
    flutter build windows --release

    if ($LASTEXITCODE -ne 0) {
        throw "Flutter build failed."
    }
}
finally {
    Pop-Location
}

$Release = Join-Path $Project $App.build.outputPath

if (!(Test-Path $Release)) {
    throw "Flutter output directory not found."
}

if (Test-Path $Staging) {
    Remove-Item $Staging -Recurse -Force
}

New-Item -ItemType Directory -Path $Staging -Force |
    Out-Null

Copy-Item "$Release\*" $Staging -Recurse -Force

Write-Host "Flutter application staged successfully."
Write-Host $Staging