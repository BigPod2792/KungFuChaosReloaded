# Runs play.cmd muted with scripted input, traces single frames at given times and makes a contact sheet of the window.
# Usage: .\capture.ps1 -Seconds 130 -TraceAt 45,60 -Name menu -Script '15000:start,...'
param([int]$Seconds=130,[int[]]$TraceAt=@(),[string]$Name='cap',[string]$Script='15000:start,20000:start,25000:start,30000:start,36000:start,42000:a,50000:a,58000:a,66000:a,74000:a,82000:a,90000:a,98000:a,110000:a,120000:a,135000:a,150000:a',[int]$Every=6,[int]$From=33,[switch]$Clean,[string]$Resolution='1080p',[string]$Shape='4:3',[switch]$UseSettings)
$p=$PSScriptRoot; Add-Type -AssemblyName System.Drawing
$flag="$p\logs\ftrace.flag"; if(Test-Path $flag){Remove-Item $flag -Confirm:$false}
$dump="$p\logs\$Name"; if(Test-Path $dump){Remove-Item $dump -Confirm:$false}
$env:RECOMP_WATCHDOG_SECS="$Seconds"; $env:RECOMP_FB_DUMP=$dump; $env:RECOMP_FB_WINDOW_DUMP_EVERY='60'; $env:RECOMP_PAD_SCRIPT=$Script; $env:RECOMP_FRAME_TRACE=$flag
if($env:KFC_SIZE){ $env:RECOMP_GPU_SIZE=$env:KFC_SIZE; $env:RECOMP_WINDOW_SIZE=$env:KFC_SIZE; $UseSettings=$true }
if($Clean){ $env:RECOMP_FB_DUMP=$null; $env:RECOMP_FB_WINDOW_DUMP_EVERY=$null; $env:RECOMP_FRAME_TRACE=$null; $env:RECOMP_QUIET='1'; $env:RECOMP_FRAME_TIMES="$p\logs\$Name.times.txt"; if(Test-Path $env:RECOMP_FRAME_TIMES){Remove-Item $env:RECOMP_FRAME_TIMES -Confirm:$false} }
$g=Start-Process cmd.exe -ArgumentList '/c',"`"$p\play.cmd`" -Mute $(if(-not $UseSettings){"-Resolution $Resolution -Shape $Shape"})" -PassThru -WindowStyle Hidden; $null=$g.Handle
$sw=[Diagnostics.Stopwatch]::StartNew(); $imgs=@(); $times=@(); $next=$From; $ti=0; $del=$null
while(-not $g.HasExited -and $sw.Elapsed.TotalSeconds -lt $Seconds+20){
  $t=$sw.Elapsed.TotalSeconds
  if($ti -lt $TraceAt.Count -and $t -ge $TraceAt[$ti]){ Set-Content $flag 'x'; $del=$t+2.5; $ti++ }
  if($del -and $t -ge $del){ Remove-Item $flag -Confirm:$false; $del=$null }
  if($t -ge $next){ try{ $ms=New-Object IO.MemoryStream (,[IO.File]::ReadAllBytes($dump)); $b=New-Object Drawing.Bitmap $ms; $imgs+=New-Object Drawing.Bitmap $b,400,300; $times+=[int]$t }catch{}; $next=$t+$Every }
  Start-Sleep -Milliseconds 250 }
Copy-Item "$p\logs\play.err.txt" "$p\logs\$Name.err.txt" -Force
if($imgs.Count){ $cols=5; $s=New-Object Drawing.Bitmap 2000,([math]::Ceiling($imgs.Count/$cols)*300); $gr=[Drawing.Graphics]::FromImage($s); $f=New-Object Drawing.Font 'Arial',14
 for($i=0;$i -lt $imgs.Count;$i++){ $x=($i%$cols)*400;$y=[math]::Floor($i/$cols)*300; $gr.DrawImage($imgs[$i],$x,$y,400,300); $gr.DrawString("$($times[$i])s",$f,[Drawing.Brushes]::Red,$x+4,$y+4) }; $s.Save("$p\logs\${Name}_sheet.png") }
"captured $($imgs.Count) frames"
