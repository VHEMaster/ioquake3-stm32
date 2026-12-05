[CmdletBinding()]
param(
    [ValidateSet('CM7','CM4','both')][string] $Core = 'both',
    [string] $BuildDir,
    [string] $SerialNumber = '',
    [string] $Programmer = 'STM32_Programmer_CLI'
)
$ErrorActionPreference = 'Stop'
if (-not $BuildDir) {
    $scriptDir = Split-Path -LiteralPath $MyInvocation.MyCommand.Path
    $BuildDir = Join-Path $scriptDir '../build/stm32-debug'
}
$program = (Get-Command $Programmer -CommandType Application).Source
$cores = @('CM7','CM4')
if ($Core -ne 'both') { $cores = @($Core) }
$images = @()
foreach ($name in $cores) {
    $images += (Resolve-Path -LiteralPath (Join-Path $BuildDir "ioq3-$name.elf")).Path
}
$connection = @('-c','port=SWD','mode=UR')
if ($SerialNumber) { $connection += "sn=$SerialNumber" }
foreach ($image in $images) {
    & $program @connection '-w' $image '-v'
    if ($LASTEXITCODE -ne 0) { throw "Programming failed: $image" }
}
& $program @connection '-rst'
if ($LASTEXITCODE -ne 0) { throw 'Reset failed' }
