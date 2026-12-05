[CmdletBinding()]
param(
    [ValidateRange(1, 65535)][int] $Port = 61234
)

$ErrorActionPreference = 'Stop'

function Find-Stm32Tool {
    param(
        [string] $Executable,
        [string[]] $Directories
    )

    $command = Get-Command $Executable -CommandType Application -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($command) { return $command.Source }

    foreach ($directory in $Directories) {
        $candidate = Join-Path $directory $Executable
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
    }

    throw "Cannot find $Executable on PATH or in an STM32CubeCLT, STM32CubeIDE or STM32Cube bundle installation."
}

$serverDirs = @()
$programmerDirs = @()
$compiler = Get-Command arm-none-eabi-gcc.exe -CommandType Application -ErrorAction SilentlyContinue |
    Select-Object -First 1
if ($compiler) {
    $toolchainDir = Split-Path -Parent (Split-Path -Parent $compiler.Source)
    $cubeRoot = Split-Path -Parent $toolchainDir
    if ($cubeRoot) {
        $serverDirs += Join-Path $cubeRoot 'STLink-gdb-server/bin'
        $programmerDirs += Join-Path $cubeRoot 'STM32CubeProgrammer/bin'
    }
}

$installRoots = @(
    (Join-Path $env:SystemDrive 'ST')
    (Join-Path $env:ProgramFiles 'STMicroelectronics')
)
if (${env:ProgramFiles(x86)}) {
    $installRoots += Join-Path ${env:ProgramFiles(x86)} 'STMicroelectronics'
}

foreach ($root in $installRoots) {
    foreach ($clt in (Get-ChildItem -LiteralPath $root -Directory -Filter 'STM32CubeCLT*' -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
        $serverDirs += Join-Path $clt.FullName 'STLink-gdb-server/bin'
        $programmerDirs += Join-Path $clt.FullName 'STM32CubeProgrammer/bin'
    }

    foreach ($ide in (Get-ChildItem -LiteralPath $root -Directory -Filter 'STM32CubeIDE*' -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
        $plugins = Join-Path $ide.FullName 'STM32CubeIDE/plugins'
        foreach ($plugin in (Get-ChildItem -LiteralPath $plugins -Directory -Filter 'com.st.stm32cube.ide.mcu.externaltools.*.win32_*' -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
            if ($plugin.Name -like '*.stlink-gdb-server.*') {
                $serverDirs += Join-Path $plugin.FullName 'tools/bin'
            }
            if ($plugin.Name -like '*.cubeprogrammer.*') {
                $programmerDirs += Join-Path $plugin.FullName 'tools/bin'
            }
        }
    }

    $programmerDirs += Join-Path $root 'STM32Cube/STM32CubeProgrammer/bin'
}

if ($env:LOCALAPPDATA) {
    $bundles = Join-Path $env:LOCALAPPDATA 'stm32cube/bundles'
    foreach ($bundle in (Get-ChildItem -LiteralPath (Join-Path $bundles 'stlink-gdbserver') -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
        $serverDirs += Join-Path $bundle.FullName 'bin'
    }
    foreach ($bundle in (Get-ChildItem -LiteralPath (Join-Path $bundles 'programmer') -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
        $programmerDirs += Join-Path $bundle.FullName 'bin'
    }
}

$server = Find-Stm32Tool 'ST-LINK_gdbserver.exe' $serverDirs
$programmer = Find-Stm32Tool 'STM32_Programmer_CLI.exe' $programmerDirs
$programmerBin = Split-Path -Parent $programmer

# VS Code can terminate the PowerShell launcher while GDB is connecting.
# Put the launcher and the inherited server process in a job so both exit.
Add-Type -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;

public static class StLinkJob
{
    [StructLayout(LayoutKind.Sequential)]
    private struct BasicLimitInformation
    {
        public long PerProcessUserTimeLimit, PerJobUserTimeLimit;
        public uint LimitFlags;
        public UIntPtr MinimumWorkingSetSize, MaximumWorkingSetSize;
        public uint ActiveProcessLimit;
        public UIntPtr Affinity;
        public uint PriorityClass, SchedulingClass;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct ExtendedLimitInformation
    {
        public BasicLimitInformation Basic;
        public ulong ReadOperationCount, WriteOperationCount, OtherOperationCount;
        public ulong ReadTransferCount, WriteTransferCount, OtherTransferCount;
        public UIntPtr ProcessMemoryLimit, JobMemoryLimit, PeakProcessMemoryUsed, PeakJobMemoryUsed;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr CreateJobObject(IntPtr attributes, IntPtr name);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool SetInformationJobObject(IntPtr job, int infoClass, ref ExtendedLimitInformation info, uint size);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);

    [DllImport("kernel32.dll")]
    private static extern IntPtr GetCurrentProcess();

    [DllImport("kernel32.dll")]
    private static extern bool CloseHandle(IntPtr handle);

    public static void Enable()
    {
        const int JobObjectExtendedLimitInformation = 9;
        const uint KillOnJobClose = 0x2000;

        IntPtr job = CreateJobObject(IntPtr.Zero, IntPtr.Zero);
        if (job == IntPtr.Zero)
            throw new Win32Exception();

        var info = new ExtendedLimitInformation();
        info.Basic.LimitFlags = KillOnJobClose;
        if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, ref info, (uint)Marshal.SizeOf(info)) ||
            !AssignProcessToJobObject(job, GetCurrentProcess()))
        {
            int error = Marshal.GetLastWin32Error();
            CloseHandle(job);
            throw new Win32Exception(error);
        }

        // Windows closes the job handle when the launcher exits.
    }
}
'@

[StLinkJob]::Enable()
Write-Output "Starting $server"
Write-Output "STM32CubeProgrammer: $programmerBin"
Set-Location -LiteralPath (Split-Path -Parent $server)
& $server '-d' '-k' '-m' '0' '-p' "$Port" '-v' '-cp' $programmerBin
exit $LASTEXITCODE
