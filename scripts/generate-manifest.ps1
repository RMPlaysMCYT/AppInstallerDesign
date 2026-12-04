param(
    [Parameter(Mandatory = $true)]
    [string]$Config,

    [Parameter(Mandatory = $true)]
    [string]$Staging
)

$ErrorActionPreference = "Stop"

$App = Get-Content $Config -Raw | ConvertFrom-Json
$Staging = (Resolve-Path $Staging).Path

$Files = @(
    Get-ChildItem $Staging -Recurse -File -Force |
        Where-Object {
            $_.FullName -ne (
                Join-Path $Staging "install-manifest.json"
            )
        } |
        ForEach-Object {
            $Relative = $_.FullName.Substring(
                $Staging.Length + 1
            ).Replace('\', '/')

            @{
                path = $Relative
                size = $_.Length
                sha256 = (
                    Get-FileHash $_.FullName -Algorithm SHA256
                ).Hash.ToLowerInvariant()
            }
        }
)

$Manifest = @{
    schemaVersion = 1
    productId = $App.productId
    productName = $App.productName
    publisher = $App.publisher
    version = $App.version
    executable = $App.build.executable
    installation = $App.installation
    uninstallation = $App.uninstallation
    files = $Files
}

$Json = $Manifest | ConvertTo-Json -Depth 10

$ManifestPath = Join-Path `
    $Staging "install-manifest.json"

[System.IO.File]::WriteAllText(
    $ManifestPath,
    $Json,
    [System.Text.UTF8Encoding]::new($false)
)

Write-Host "Installation manifest generated."