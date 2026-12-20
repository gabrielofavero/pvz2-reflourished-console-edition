# Checked download failure/cleanup tests without a network or external packages.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\scripts\build-environment.ps1')
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\out\bootstrap'))
New-Item -ItemType Directory -Path $root -Force | Out-Null
$scratch = Join-Path $root ('test-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $scratch | Out-Null
function Assert-True($Condition, [string]$Message) { if (-not $Condition) { throw $Message } }
try {
    $destination = Join-Path $scratch 'download.bin'
    [IO.File]::WriteAllText($destination, 'original')
    $hash = (Get-FileHash -LiteralPath $destination).Hash
    Get-CheckedDownload 'https://invalid.example/test' $destination $hash
    $rejected = $false
    try { Get-CheckedDownload 'https://invalid.example/test' $destination ('0' * 64) }
    catch { $rejected = $_.Exception.Message -like '*does not match its pin*' }
    Assert-True $rejected 'Corrupt cached input was not rejected'
    Assert-True ((Get-Content -LiteralPath $destination -Raw) -eq 'original') 'Cached input was modified'
    Remove-Item -LiteralPath $destination
    function Invoke-BuildCommand([string]$File, [string[]]$Arguments) {
        $partialPath = $Arguments[[Array]::IndexOf($Arguments, '-o') + 1]
        [IO.File]::WriteAllText($partialPath, 'interrupted')
        throw 'Simulated interrupted download'
    }
    $rejected = $false
    try { Get-CheckedDownload 'https://invalid.example/test' $destination $hash }
    catch { $rejected = $_.Exception.Message -eq 'Simulated interrupted download' }
    Assert-True $rejected 'Download error was swallowed'
    Assert-True (-not (Test-Path -LiteralPath "$destination.partial")) 'Partial download was not cleaned'
    Assert-True (-not (Test-Path -LiteralPath $destination)) 'Failed input was published'
    $rejected = $false
    try { Get-BuildConfiguration 'C:\unsafe path' 'C:\msys64' }
    catch { $rejected = $_.Exception.Message -like '*short ASCII*' }
    Assert-True $rejected 'Unsupported build path was accepted'
    $missingRef = 'refs/heads/bootstrap-missing-' + [guid]::NewGuid().ToString('N')
    $probe = Invoke-GitProbe @('rev-parse', '--verify', $missingRef)
    Assert-True ($probe.ExitCode -ne 0) 'Expected failing Git probe did not preserve its exit status'
    $fixture = Join-Path $scratch 'source'
    & git init -q $fixture
    if ($LASTEXITCODE) { throw 'Cannot initialize checkout fixture' }
    & git -C $fixture -c user.name=BootstrapTest -c user.email=bootstrap@example.invalid -c commit.gpgsign=false commit --allow-empty -qm fixture
    if ($LASTEXITCODE) { throw 'Cannot create checkout fixture commit' }
    $headBefore = & git -C $fixture rev-parse HEAD
    [IO.File]::WriteAllText((Join-Path $fixture 'local-work.txt'), 'preserve me')
    $rejected = $false
    try { Get-PinnedCheckout 'https://invalid.example/repo.git' ('0' * 40) $fixture }
    catch { $rejected = $_.Exception.Message -like '*Existing checkout was not reset*' }
    Assert-True $rejected 'Wrong source revision was not rejected'
    Assert-True ((& git -C $fixture rev-parse HEAD) -eq $headBefore) 'Existing checkout revision was changed'
    Assert-True ((Get-Content -LiteralPath (Join-Path $fixture 'local-work.txt') -Raw) -eq 'preserve me') 'Local dependency work was changed'
    Write-Host 'Build environment checks passed.'
} finally {
    if ([IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($scratch)) -ne $root) { throw 'Unexpected test scratch path' }
    Remove-Item -LiteralPath $scratch -Recurse -Force
}
