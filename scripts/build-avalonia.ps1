param(
    [Parameter(Mandatory = $true)]
    [string]$Config
)

$ErrorActionPreference = "Stop"

$Root = Split-Path $PSScriptRoot -Parent
$App = Get-Content $Config -Raw | ConvertFrom-Json

$Project = Join-Path `
    $App.build.projectPath `
    $App.build.projectFile

$Staging = Join-Path $Root "staging\$($App.productId)"

if (Test-Path $Staging) {
    Remove-Item $Staging -Recurse -Force
}

dotnet publish $Project `
    -c Release `
    -r win-x64 `
    --self-contained true `
    -o $Staging

if ($LASTEXITCODE -ne 0) {
    throw "Avalonia publish failed."
}

Write-Host "Avalonia application staged successfully."
Write-Host $Staging