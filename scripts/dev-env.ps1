# Read local development settings without executing the .env file.
# SPDX-License-Identifier: MIT
function Get-DevEnv([string]$Root) {
    $settings = @{}
    $file = Join-Path $Root '.env'
    if (Test-Path -LiteralPath $file -PathType Leaf) {
        foreach ($line in Get-Content -LiteralPath $file -Encoding UTF8) {
            if ($line -match '^\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.*?)\s*$') {
                $key, $value = $Matches[1], $Matches[2]
                if ($value -match '^"(.*)"$' -or $value -match "^'(.*)'$") { $value = $Matches[1] }
                $settings[$key] = $value
            }
        }
    }
    return $settings
}

function Resolve-DevEnvPath([string]$Root, [string]$Path) {
    if (-not [IO.Path]::IsPathRooted($Path)) { $Path = [IO.Path]::Combine($Root, $Path) }
    [IO.Path]::GetFullPath($Path)
}
