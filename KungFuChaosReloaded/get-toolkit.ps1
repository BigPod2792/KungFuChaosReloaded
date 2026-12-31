# Fetches the xboxrecomp toolkit at the version this port is made for and applies
# toolkit.patch. Usage: .\get-toolkit.ps1 [-To <folder>]   (default: next to this folder)
#
# After changing the toolkit, write the patch again with: .\get-toolkit.ps1 -Save
param([string]$To, [switch]$Save)
$ErrorActionPreference = 'Stop'
$commit = 'e71693b'     # v0.19.0
if (-not $To) { $To = Join-Path (Split-Path $PSScriptRoot) 'xboxrecomp' }
$patch = "$PSScriptRoot\toolkit.patch"
if ($Save) {
    git -C $To add --intent-to-add -- src
    git -C $To diff --binary "--output=$patch" $commit -- src
    if ($LASTEXITCODE) { throw 'git diff failed' }
    "{0}: {1:N0} KB" -f $patch, ((Get-Item $patch).Length / 1KB)
    return
}
if (Test-Path $To) { throw "$To exists already" }
git clone --quiet https://github.com/sp00nznet/xboxrecomp.git $To
if ($LASTEXITCODE) { throw 'git clone failed' }
git -C $To checkout --quiet $commit
if ($LASTEXITCODE) { throw 'git checkout failed' }
git -C $To apply --whitespace=nowarn $patch
if ($LASTEXITCODE) { throw 'toolkit.patch does not apply' }
"Toolkit ready in $To"
