# Runs the game for a limited time with logging, then stops it.
# Usage: .\run-test.ps1 -Seconds 30 -Name boot -Env @{RECOMP_PB_EXEC='1'}
param([int]$Seconds = 30, [string]$Name = 'run', [hashtable]$Env = @{})
$proj = $PSScriptRoot
foreach ($k in $Env.Keys) { [Environment]::SetEnvironmentVariable($k, $Env[$k], 'Process') }
$log = "$proj\logs\$Name"
$proc = Start-Process -FilePath "$proj\build\Release\kungfuchaos.exe" -WorkingDirectory $proj -PassThru -RedirectStandardOutput "$log.out.txt" -RedirectStandardError "$log.err.txt"
$null = $proc.Handle
if ($proc.WaitForExit($Seconds * 1000)) { "exited by itself, code 0x{0:X8}" -f $proc.ExitCode }
else { "still running after ${Seconds}s (cpu {0:N1}s); stopping it" -f $proc.TotalProcessorTime.TotalSeconds; Stop-Process -Id $proc.Id -Force }
