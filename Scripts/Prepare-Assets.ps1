[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string] $Destination,
    [string] $Source = (Join-Path $PSScriptRoot '../datapack'),
    [switch] $BaseOnly
)
$ErrorActionPreference = 'Stop'
$Source = (Resolve-Path -LiteralPath $Source).Path
$Destination = $PSCmdlet.GetUnresolvedProviderPathFromPSPath($Destination)
$games = @('baseq3', 'missionpack')
if ($BaseOnly) { $games = @('baseq3') }

# Validate both input archives before making any changes.
foreach ($game in $games) {
    $zip = Join-Path $Source "$game.zip"
    $file = Get-Item -LiteralPath $zip
    if ($file.Length -lt 1024 -and
        (Get-Content -LiteralPath $zip -TotalCount 1) -eq 'version https://git-lfs.github.com/spec/v1') {
        throw "$zip is an LFS pointer. Run git lfs pull --include='datapack/*.zip' explicitly."
    }
}

New-Item -ItemType Directory -Path $Destination -Force | Out-Null
foreach ($game in $games) {
    $temp = Join-Path ([System.IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString())
    try {
        Expand-Archive -LiteralPath (Join-Path $Source "$game.zip") -DestinationPath $temp
        $content = $temp
        $children = @(Get-ChildItem -LiteralPath $temp -Force)
        if ($children.Count -eq 1 -and $children[0].PSIsContainer -and
            $children[0].Name -eq $game) {
            $content = $children[0].FullName
        }
        if ($game -eq 'baseq3' -and -not (Test-Path (Join-Path $content 'default.cfg'))) {
            throw 'baseq3.zip must contain extracted game files, optionally under a baseq3 directory.'
        }
        if (Get-ChildItem -LiteralPath $content -Filter '*.pk3' -File -Recurse | Select-Object -First 1) {
            throw "$game contains PK3 files; extract them in patch order before preparing assets."
        }
        $target = Join-Path $Destination $game
        New-Item -ItemType Directory -Path $target -Force | Out-Null
        Get-ChildItem -LiteralPath $content -Force | ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination $target -Recurse -Force
        }
        Write-Host "Prepared $target"
    } finally {
        if (Test-Path -LiteralPath $temp) {
            Remove-Item -LiteralPath $temp -Recurse -Force
        }
    }
}
New-Item -ItemType Directory -Path (Join-Path $Destination 'appdata') -Force | Out-Null
Write-Host "Assets ready: $Destination"
