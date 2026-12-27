<#
.SYNOPSIS
    Builds the real guest's two halves for the console: the translated image (tools/snxtl)
    and the memory image with its host-call stubs (tools/elf-image.py).

.DESCRIPTION
    The probe proved the mechanisms on a guest of two globals. This builds the guest itself:
    the four libraries at the addresses the runtime's loader gives them, every relocation the
    build can resolve already applied, and one numbered `svc #i; ret` stub for each host
    symbol the guest calls. What ships to the console is then:
      pvz2_native.dll   the translated code (this script's -OutDll)
      pvz2_guest.img    the guest's memory, relocations and stub addresses in place
    and two generated headers that say where everything is.

    The stub page's base and count are chosen here, from the image builder's own geometry,
    and passed to the translator: both must agree or a host call lands on nothing.

.PARAMETER Layout
    The guest layout (xbox\aot\layout-1.5.0.txt, or a copy whose paths point at the
    unpacked APK). Paths are read relative to the layout file.

.PARAMETER Msys2Root
    Where MSYS2 (and its clang for aarch64) lives.

.PARAMETER WorkRoot
    Where snxtl and its caches live: the output of scripts\build-translator.ps1.

.PARAMETER OutDir
    Where the image, the memory image and the manifest go. Defaults to <WorkRoot>\guest-build.

.PARAMETER Hints
    A folder of reviewed, hash-bound hints from tools/aot_audit.py review.

.PARAMETER AllowUnverifiedHints
    Explicit opt-in for legacy raw hint files without capture provenance.

.PARAMETER Hooks
    The mod's hook table (deps\reflourished-darwin\data\hooks-<ver>.json). When given, the
    hook sites are baked into the guest first (tools\build-hooks.py): the sites' prologues
    become slot dispatches, the trampolines go into a synthetic module, and the mod's
    A64HookFunction/A64HookFunctionV entries become host calls. Both halves are then built
    from the patched layout.

.PARAMETER Python
    The Python that runs tools\elf-image.py.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Layout,
    [string]$Msys2Root,
    [string]$WorkRoot,
    [string]$OutDir = '',
    [string]$Hints = '',
    [switch]$AllowUnverifiedHints,
    [string]$Hooks = '',
    [string]$Python = 'python',
    [string]$Snxtl
)

$ErrorActionPreference = 'Stop'

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    . (Join-Path $PSScriptRoot 'build-environment.ps1')
    $configuration = Get-BuildConfiguration $WorkRoot $Msys2Root
    $WorkRoot = $configuration.WorkRoot
    $Msys2Root = $configuration.Msys2Root
    if (-not $Snxtl) { $Snxtl = Join-Path $WorkRoot 'snxtl-build\snxtl.exe' }
    $repo = Split-Path -Parent $PSScriptRoot
    if (-not $OutDir) { $OutDir = Join-Path $WorkRoot 'guest-build' }
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
    $OutDir = (Resolve-Path -LiteralPath $OutDir).Path
    $Layout = (Resolve-Path $Layout).Path

    function Say($m) { Write-Host "[guest] $m" -ForegroundColor Cyan }

    if (-not (Test-Path $snxtl)) { throw "no snxtl at $snxtl - run scripts\build-translator.ps1 first" }
    if (-not (Get-Command $Python -ErrorAction SilentlyContinue)) { throw "no Python ($Python)" }

    Say 'checking switch discovery regressions'
    & $Python (Join-Path $repo 'tools\test-elf-image.py')
    if ($LASTEXITCODE -ne 0) { throw 'AArch64 switch discovery regression failed' }

    # ---------------------------------------------------------------- the mod's hooks

    $reservedStubs = @('3800=OpenSL.Entries', '3814=OpenSL.Configuration',
                       '3840=JavaVM.GetEnv', '4080=JNI.GetModule')
    $coverage = @()
    if ($Hooks) {
        $Hooks = (Resolve-Path $Hooks).Path
        $coveragePath = Join-Path $repo 'xbox\aot\startup-coverage-1.5.0.json'
        $layoutFiles = @{}
        foreach ($line in Get-Content -LiteralPath $Layout) {
            if ($line -match '^\s*([^#].*?)\s+0x[0-9a-f]+\s*$') {
                $entry = $Matches[1].Trim()
                $layoutFiles[[IO.Path]::GetFileName($entry)] = $entry
            }
        }
        foreach ($candidate in (Get-Content -LiteralPath $coveragePath -Raw | ConvertFrom-Json)) {
            $entry = $layoutFiles[$candidate.library]
            if (!$entry) { continue }
            if (![IO.Path]::IsPathRooted($entry)) { $entry = Join-Path (Split-Path -Parent $Layout) $entry }
            if ((Get-FileHash -LiteralPath $entry -Algorithm SHA256).Hash -eq $candidate.sha256) {
                $coverage += $candidate
            }
        }
        Say 'baking the hook sites'
        $hookDir = Join-Path $OutDir 'hooks'
        & $Python (Join-Path $repo 'tools\build-hooks.py') $Layout $Hooks $hookDir
        if ($LASTEXITCODE -ne 0) { throw "build-hooks.py failed (exit $LASTEXITCODE)" }
        # Both halves read the layout the baker wrote: patched libraries plus hooks.so.
        $Layout = Join-Path $hookDir 'layout.txt'
        $reservedStubs += '4096=A64HookFunction', '4097=A64HookFunctionV', '4101=InlineReview',
                          '4102=InlineNarration', '4103=InlineRock', '4104=InlineAddPlayer',
                          '4105=InlineMapAlmanac', '4106=InlineMapAlmanacWidth', '4107=BottomHudPosition'
        Copy-Item (Join-Path $hookDir 'hook_table.h') (Join-Path $repo 'xbox\host\hook_table.h') -Force
        Say 'wrote xbox\host\hook_table.h'
    }

    # ---------------------------------------------------------------- the memory image

    Say 'building the memory image (relocations and host-call stubs)'
    $img = Join-Path $OutDir 'pvz2_guest.img'
    $report = Join-Path $OutDir 'image-report.json'
    $stubs = Join-Path $OutDir 'stubs.json'
    $symbols = Join-Path $OutDir 'symbols.json'
    $nimbleLaunch = 'libPVZ2.so:Java_com_ea_nimble_bridge_NimbleCppApplicationLifeCycle_onApplicationLaunch'
    $want = "__cxa_guard_acquire,__cxa_guard_release,libNimble.so:JNI_OnLoad,libPVZ2.so:JNI_OnLoad,A64HookFunction,A64HookFunctionV,$nimbleLaunch"
    & $Python (Join-Path $repo 'tools\elf-image.py') $Layout $img `
            --stubs auto --stubs-out $stubs --symbols-out $symbols --want $want `
            --weak-host pthread_create,pthread_key_delete `
            --imports-out (Join-Path $OutDir 'imports.json') --reserve ($reservedStubs -join ',') |
            Set-Content -LiteralPath $report -Encoding UTF8
    if ($LASTEXITCODE -ne 0) { throw "elf-image.py failed (exit $LASTEXITCODE)" }

    $reviewed = $null
    if ($Hints) {
        $hintManifest = Join-Path $Hints 'reviewed-hints.json'
        if (Test-Path -LiteralPath $hintManifest -PathType Leaf) {
            & $Python (Join-Path $repo 'tools\aot_audit.py') validate $Hints $report
            if ($LASTEXITCODE -ne 0) { throw 'Reviewed hints do not match the actual baked guest libraries.' }
            $reviewed = Get-Content -LiteralPath $hintManifest -Raw | ConvertFrom-Json
        } elseif (-not $AllowUnverifiedHints) {
            throw 'Hints require reviewed-hints.json. Use tools/aot_audit.py review or explicitly opt into legacy unverified hints.'
        }
    }

    $geo = Get-Content $symbols -Raw | ConvertFrom-Json
    $stubTable = Get-Content $stubs -Raw | ConvertFrom-Json
    $constructorGroups = @('libc++_shared.so', 'libNimble.so', 'libPVZ2.so', 'libRFLib.so')
    $constructors = @(
        foreach ($group in $constructorGroups) {
            $geo.constructors.$group
        }
    )
    $startup = Join-Path $OutDir 'startup-entries.txt'
    $startupPcs = @($constructors) + @($geo.symbols.'libNimble.so:JNI_OnLoad'.address, $geo.symbols.'libPVZ2.so:JNI_OnLoad'.address)
    $startupPcs += $geo.symbols.$nimbleLaunch.address
    $startupPcs += @($geo.code_relocations)
    $startupPcs += @($geo.jump_targets)
    $startupPcs += @($geo.function_prologues)
    if ($reviewed) {
        foreach ($module in $reviewed.modules.PSObject.Properties) {
            $moduleBase = [uint64]$geo.libraries.($module.Name).base
            $startupPcs += @($module.Value.offsets | ForEach-Object { $moduleBase + [Convert]::ToUInt64($_, 16) })
        }
    }
    foreach ($module in $coverage) {
        $moduleBase = [uint64]$geo.libraries.($module.library).base
        $startupPcs += @($module.offsets | ForEach-Object { $moduleBase + [Convert]::ToUInt64($_, 16) })
        Say ("adding {0} recorded startup entries for {1}" -f $module.offsets.Count, $module.library)
    }
    Say ("adding {0} relative jump table targets" -f $geo.jump_targets.Count)
    Say ("adding {0} frame prologues" -f $geo.function_prologues.Count)
    $startupPcs | Sort-Object -Unique | ForEach-Object { '{0:x}' -f [uint64]$_ } | Set-Content -Path $startup -Encoding ascii
    Say ("image {0:N1} MB, base 0x{1:x}, span 0x{2:x}" -f ($geo.image_span / 1MB), $geo.image_base, $geo.image_span)
    Say ("stubs {0}, base 0x{1:x}, host symbols {2}" -f $stubTable.count, $stubTable.base, ($stubTable.stubs.Count - 1))

    # ---------------------------------------------------------------- the translated image

    Say 'translating the code'
    $dll = Join-Path $OutDir 'pvz2_native.dll'
    $cache = Join-Path $OutDir 'cache'
    if (Test-Path $cache) {
        $cacheDir = Get-Item -LiteralPath $cache
        if ($cacheDir.Parent.FullName -ne (Get-Item -LiteralPath $OutDir).FullName -or $cacheDir.LinkType) {
            throw "unexpected cache path: $cache"
        }
        Remove-Item -LiteralPath $cacheDir.FullName -Recurse -Force
    }
    $env:PATH = (Join-Path $Msys2Root 'clang64\bin') + ';' + $env:PATH
    $snxtlArgs = @('--layout', $Layout, '--cache', $cache, '--out', $dll,
                   '--stubs', ('0x{0:x}' -f [uint64]$stubTable.base), [string]$stubTable.count,
                   '--startup-entries', $startup)
    if ($Hints) { $snxtlArgs += @('--hints', $Hints) }
    & $snxtl @snxtlArgs
    if ($LASTEXITCODE -ne 0) { throw "snxtl failed (exit $LASTEXITCODE)" }
    if (-not (Test-Path $dll)) { throw "no image at $dll" }
    & $Python (Join-Path $repo 'tools\verify-aot-coverage.py') $dll $symbols $startup
    if ($LASTEXITCODE -ne 0) { throw "The translated guest is missing required AOT coverage" }
    & $Python (Join-Path $repo 'tools\aot_audit.py') identity $OutDir (Join-Path $OutDir 'aot-identity.json')
    if ($LASTEXITCODE -ne 0) { throw 'Could not bind the verified guest to its library identities.' }
    Say ("translated image {0:N1} MB" -f ((Get-Item $dll).Length / 1MB))

    # ---------------------------------------------------------------- the generated headers

    . (Join-Path $PSScriptRoot 'guest-headers.ps1')
    Write-GuestHeaders $geo $stubTable (Join-Path $repo 'xbox\host')
    Say 'wrote xbox\host\guest_pcs.h and guest_stub_symbols.h'

    Say "ready: .\scripts\build-xbox-package.ps1 -Version X.Y.Z.0 -AotDll '$dll' -RealGuestImage '$img'"
    Say "check first: $(Join-Path $WorkRoot 'aot-probe\aotprobe.exe') guest '$dll' '$img'"
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "Guest build $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished guest build $pvz2BuildStatus."
    }
}
