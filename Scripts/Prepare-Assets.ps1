[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string] $Destination,
    [string] $Source,
    [switch] $BaseOnly
)
$ErrorActionPreference = 'Stop'
if (-not $Source) { $Source = Join-Path $PSScriptRoot '../datapack' }
$Source = $PSCmdlet.GetUnresolvedProviderPathFromPSPath($Source)
$Destination = $PSCmdlet.GetUnresolvedProviderPathFromPSPath($Destination)
$games = @('baseq3', 'missionpack')
if ($BaseOnly) { $games = @('baseq3') }

Add-Type -AssemblyName System.IO.Compression.FileSystem

$archives = @{}
foreach ($game in $games) {
    $gameSource = Join-Path $Source $game
    if (-not (Test-Path -LiteralPath $gameSource -PathType Container)) {
        throw "Copy the original ${game} PK3 files to '$gameSource'. Use -BaseOnly for Quake III Arena alone."
    }

    [string[]] $paths = @(Get-ChildItem -LiteralPath $gameSource -Filter '*.pk3' -File |
        ForEach-Object { $_.FullName })
    if ($paths.Count -eq 0) {
        throw "No PK3 files in '$gameSource'. Copy the original game archives there."
    }

    # Quake gives later package names priority, so later extracts overwrite earlier files.
    [Array]::Sort($paths, [StringComparer]::OrdinalIgnoreCase)
    $archives[$game] = $paths
}

$stage = Join-Path ([System.IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString())
try {
    foreach ($game in $games) {
        $content = Join-Path $stage $game
        [System.IO.Directory]::CreateDirectory($content) | Out-Null
        $prefix = $content + [System.IO.Path]::DirectorySeparatorChar

        foreach ($path in $archives[$game]) {
            $archive = [System.IO.Compression.ZipFile]::OpenRead($path)
            try {
                foreach ($entry in $archive.Entries) {
                    $name = $entry.FullName.Replace('\', '/')
                    if ($name -match '^/|:|(^|/)\.\.(/|$)|[. ](/|$)') {
                        throw "Invalid entry '$($entry.FullName)' in '$path'."
                    }
                    $target = [System.IO.Path]::GetFullPath([System.IO.Path]::Combine($content, $name))
                    if (-not $target.StartsWith($prefix, [StringComparison]::Ordinal)) {
                        throw "Invalid entry '$($entry.FullName)' in '$path'."
                    }

                    if ($name.EndsWith('/')) {
                        [System.IO.Directory]::CreateDirectory($target) | Out-Null
                    } else {
                        [System.IO.Directory]::CreateDirectory([System.IO.Path]::GetDirectoryName($target)) | Out-Null
                        [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target, $true)
                    }
                }
            } finally {
                $archive.Dispose()
            }
        }

        if ($game -eq 'baseq3' -and -not (Test-Path -LiteralPath (Join-Path $content 'default.cfg') -PathType Leaf)) {
            throw "The baseq3 PK3 files did not provide default.cfg. Include the original Quake III Arena baseq3/pak0.pk3 and its patch archives."
        }
    }

    # Stage both games before touching existing game files or appdata.
    foreach ($game in $games) {
        $content = Join-Path $stage $game
        $target = Join-Path $Destination $game
        [System.IO.Directory]::CreateDirectory($target) | Out-Null
        Get-ChildItem -LiteralPath $content -Force | ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination $target -Recurse -Force
        }
        Write-Host "Prepared $target"
    }
    [System.IO.Directory]::CreateDirectory((Join-Path $Destination 'appdata')) | Out-Null
    Write-Host "Assets ready: $Destination"
} finally {
    if (Test-Path -LiteralPath $stage) {
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
}
