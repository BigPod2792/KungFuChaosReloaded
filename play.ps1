# Starts Kung Fu Chaos. Close the game window to quit.
# Usage: .\play.ps1 [-Resolution 480p|1080p|1440p|4K] [-Shape 4:3|16:9|16:10] [-Mute] [-Fullscreen] [-Cpu]
# Keys: WASD = left stick, arrows = D-pad, Z X C V = A B X Y, Enter = Start, Backspace = Back,
#       1 / 3 = triggers, Q / E = White / Black, I J K L = right stick.
param([switch]$Mute, [ValidateSet('480p','1080p','1440p','4K')][string]$Resolution, [ValidateSet('4:3','16:9','16:10')][string]$Shape, [switch]$Fullscreen, [switch]$Cpu, [string]$Exe, [string]$SaveDir)
& "$PSScriptRoot\..\recomp-framework\scripts\play.ps1" -Project $PSScriptRoot -Resolution $Resolution -Shape $Shape `
    -Mute:$Mute -Fullscreen:$Fullscreen -Cpu:$Cpu -Exe $Exe -SaveDir $SaveDir
