# Build the desktop-only lazy translation bridge using the installed pinned toolchain.
[CmdletBinding()]
param([string]$WorkRoot, [string]$Msys2Root, [string]$Probe)
$ErrorActionPreference = 'Stop'

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    . (Join-Path $PSScriptRoot 'build-environment.ps1')
    $config = Get-BuildConfiguration $WorkRoot $Msys2Root
    $prefix = Join-Path $config.WorkRoot 'prefix'
    $scarlet = Join-Path $config.WorkRoot 'ScarletNX'
    $buildLock = Get-Content -LiteralPath (Join-Path $config.Root 'build-lock.json') -Raw | ConvertFrom-Json
    if ((& git -C $scarlet rev-parse HEAD) -ne $buildLock.scarletNxCommit -or $LASTEXITCODE) {
        throw 'The JIT bridge requires the pinned ScarletNX source and installed recompiler.'
    }
    $out = Join-Path $config.WorkRoot 'dev-audit-jit'
    if (-not $Probe) { $Probe = Join-Path $config.WorkRoot 'dev-xbox-probe\aotprobe.exe' }
    if (-not (Test-Path -LiteralPath $probe)) { throw 'Build the audit probe first.' }
    Assert-BuildSpace @(@{Path=$config.Root;Bytes=64MB}, @{Path=$config.WorkRoot;Bytes=2GB}, @{Path=$env:TEMP;Bytes=512MB})
    New-Item -ItemType Directory -Path $out -Force | Out-Null
    $lock = Enter-BuildLock (Join-Path $config.WorkRoot '.pvz2-audit-jit.lock')
    $stage = Join-Path $out ('stage-' + [guid]::NewGuid().ToString('N'))
    try {
        $bin = Join-Path $config.Msys2Root 'clang64\bin'
        $originalPath = $env:PATH
        $env:PATH = "$bin;$originalPath"
        New-Item -ItemType Directory -Path $stage | Out-Null
        $llvm = @(Get-ChildItem -LiteralPath (Join-Path $config.Msys2Root 'clang64\lib') -Filter 'libLLVM-*.dll.a' -File)
        if ($llvm.Count -ne 1) { throw 'Expected one LLVM import library from the pinned CLANG64 toolchain.' }
        $dll = Join-Path $stage 'pvz2_audit_jit.dll'
        & (Join-Path $bin 'clang.exe') -shared -O2 `
            "-I$scarlet/src" "-I$prefix/include" "-I$prefix/include/scarletnx" `
            "-I$scarlet/build/lib/src/common/decodetree/a64" (Join-Path $config.Root 'tools\audit-jit\bridge.c') `
            (Join-Path $prefix 'lib\libscarletnx-recompiler.a') $llvm[0].FullName -pthread -ladvapi32 -o $dll
        if ($LASTEXITCODE) { throw 'JIT bridge compilation failed.' }
        # Discover transitive imports from the same CLANG64 bin directory. System
        # DLLs remain system-provided; every non-system dependency is pinned.
        $queue = [Collections.Generic.Queue[string]]::new()
        $queue.Enqueue($dll)
        $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        while ($queue.Count) {
            $file = $queue.Dequeue()
            foreach ($line in (& (Join-Path $bin 'llvm-objdump.exe') -p $file)) {
                if ($line -match 'DLL Name:\s+(\S+)$') {
                    $name = $Matches[1]
                    $dependency = Join-Path $bin $name
                    if ((Test-Path -LiteralPath $dependency -PathType Leaf) -and $seen.Add($name)) {
                        Copy-Item -LiteralPath $dependency -Destination $stage
                        $queue.Enqueue((Join-Path $stage $name))
                    }
                }
            }
        }
        $env:PATH = "$stage;$originalPath"
        & $probe jit-bridge-test $dll
        if ($LASTEXITCODE) { throw 'JIT bridge native self-test failed.' }
        foreach ($file in @($dll) + @($seen | ForEach-Object { Join-Path $stage $_ })) {
            $destination = Join-Path $out (Split-Path -Leaf $file)
            & python -c 'import os,sys;os.replace(sys.argv[1],sys.argv[2])' $file $destination
            if ($LASTEXITCODE) { throw 'Could not publish verified bridge dependency.' }
        }
        Get-FileHash -LiteralPath (Join-Path $out 'pvz2_audit_jit.dll') -Algorithm SHA256
    } finally {
        if ($originalPath) { $env:PATH = $originalPath }
        $lock.Dispose()
        if (Test-Path -LiteralPath $stage) {
            $owned = Get-Item -LiteralPath $stage
            if ($owned.Parent.FullName -ne (Get-Item -LiteralPath $out).FullName -or $owned.LinkType) { throw "Unexpected JIT stage path: $stage" }
            Remove-Item -LiteralPath $stage -Recurse -Force
        }
    }
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "Audit JIT build $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished audit jit build $pvz2BuildStatus."
    }
}
