# Regenerates the analysis and C code for Kung Fu Chaos from game\default.xbe.
# Usage: .\regen.ps1              (everything)
#        .\regen.ps1 -SkipAnalysis (C generation only)
param([switch]$SkipAnalysis)
& "$PSScriptRoot\..\recomp-framework\scripts\regen.ps1" -Project $PSScriptRoot -SkipAnalysis:$SkipAnalysis
