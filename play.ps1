# Starts Kung Fu Chaos. Close the game window to quit.
# Usage: .\play.ps1 [-Resolution 480p|1080p|1440p|4K] [-Shape 4:3|16:9|16:10] [-Mute] [-Fullscreen] [-Cpu]
# Keys: WASD = left stick, arrows = D-pad, Z X C V = A B X Y, Enter = Start, Backspace = Back,
#       1 / 3 = triggers, Q / E = White / Black, I J K L = right stick.
param([switch]$Mute, [ValidateSet('480p','1080p','1440p','4K')][string]$Resolution, [ValidateSet('4:3','16:9','16:10')][string]$Shape, [switch]$Fullscreen, [switch]$Cpu, [string]$Exe, [string]$SaveDir)
$proj = $PSScriptRoot
$exe = $(if ($Exe) { $Exe } else { "$proj\build\Release\kungfuchaos.exe" })
if (-not (Test-Path $exe)) { throw "Not built yet: $exe" }
New-Item -ItemType Directory -Force "$proj\logs", "$proj\saves" | Out-Null
$settings = @{
    RECOMP_PB_EXEC = '1'; RECOMP_PB_WALK = 'dma'; RECOMP_PGRAPH_TRAP = '1'; RECOMP_VBLANK = 'paced'
    RECOMP_TITLE_KEVENTS = '1'; RECOMP_AC97_READY = '1'
    # Give freed memory back: without it every video and arena leaks textures until a load fails and the game crashes.
    RECOMP_HEAP_RECLAIM = '1'
    RECOMP_USB = '1'; RECOMP_USB_PADS = 'auto'; RECOMP_KEYBOARD = '1'
    RECOMP_FB_WINDOW = '1'; RECOMP_WINDOW_SCALE = '2'
    # Hold frames to the console's 60 Hz: the game hangs at a load if flips outrun the display.
    RECOMP_FLIP_PACING = '1'
    # One CPU, as on the console: without it DirectSound's interrupt work can crash on a sound list being edited.
    RECOMP_DISPATCH_GATE = '1'
    # Draw on the graphics card; -Cpu goes back to the slow reference renderer.
    RECOMP_GPU = $(if ($Cpu) { '0' } else { '1' }); RECOMP_SHADER_CACHE = "$proj\shadercache"
    RECOMP_SAVE_DIR = $(if ($SaveDir) { $SaveDir } else { "$proj\saves" }); RECOMP_KERNEL_LOG_BUDGET = '0'; RECOMP_QUIET = '1'   # periodic reports cost a visible hitch
}
# Resolution and shape for this run; otherwise settings.ini, which the game's Options > Video writes.
# The window is made smaller if it does not fit the desktop.
$settings.KFC_RESOLUTION = $Resolution; $settings.KFC_SHAPE = $Shape
if ($Cpu -and -not $env:RECOMP_WINDOW_SIZE) { $settings.RECOMP_WINDOW_SIZE = '1440x1080' }
if ($Mute) { $settings.RECOMP_MUTE = '1' }
if ($Fullscreen) { $settings.RECOMP_FULLSCREEN = '1' }
foreach ($k in $settings.Keys) { [Environment]::SetEnvironmentVariable($k, $settings[$k], 'Process') }
$game = Start-Process -FilePath $exe -WorkingDirectory $proj -PassThru -RedirectStandardOutput "$proj\logs\play.out.txt" -RedirectStandardError "$proj\logs\play.err.txt"
$null = $game.Handle
$game.WaitForExit()
"Game closed (code 0x{0:X8}). Log: {1}" -f $game.ExitCode, "$proj\logs\play.err.txt"
