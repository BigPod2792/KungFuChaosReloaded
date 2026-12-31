# Regenerates the analysis and C code for Kung Fu Chaos from game\default.xbe.
# Usage: .\regen.ps1              (everything)
#        .\regen.ps1 -SkipAnalysis (C generation only)
param([switch]$SkipAnalysis)
$ErrorActionPreference = 'Stop'
$proj = $PSScriptRoot
$kit  = (Resolve-Path "$proj\..\xboxrecomp").Path
$py   = "$kit\.venv\Scripts\python.exe"
$xbe  = "$proj\game\default.xbe"
$out  = "$proj\analysis"
function Invoke-Step([string]$name, [string[]]$stepArgs) {
    Write-Output "=== $name"
    $t = Get-Date
    & $py @stepArgs
    if ($LASTEXITCODE -ne 0) { throw "$name failed with exit code $LASTEXITCODE" }
    Write-Output ("    {0:N0}s" -f ((Get-Date) - $t).TotalSeconds)
}
Push-Location $kit
try {
    if (-not $SkipAnalysis) {
        Invoke-Step 'parse'  @('-m','tools.xbe_parser',$xbe,'--json',"$proj\game\default_analysis.json")
        Invoke-Step 'disasm' @('-m','tools.disasm',$xbe,'-o',"$out\disasm",'-v','--seed-functions',"$proj\seeds.json")
        Invoke-Step 'func_id' @('-m','tools.func_id',$xbe,'-v','--functions',"$out\disasm\functions.json",'--strings',"$out\disasm\strings.json",'--xrefs',"$out\disasm\xrefs.json",'-o',"$out\func_id")
        Invoke-Step 'abi'    @('-m','tools.abi_analysis',$xbe,'-v','--disasm-dir',"$out\disasm",'--func-id-dir',"$out\func_id",'--output-dir',"$out\abi")
    }
    Invoke-Step 'recomp' @('-m','tools.recomp',$xbe,'--all','--split','250','--game-name','Kung Fu Chaos','--disasm-dir',"$out\disasm",'--func-id-dir',"$out\func_id",'--abi-dir',"$out\abi",'-o',"$out\recomp",'--gen-dir',"$proj\src\recomp\gen",'--exclude-manual',"$proj\src\recomp_manual.c")
} finally { Pop-Location }
