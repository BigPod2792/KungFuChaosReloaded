# Makes launcher.ico from icon.png, at every size Windows asks for.
Add-Type -AssemblyName System.Drawing
$art = New-Object Drawing.Bitmap (Join-Path $PSScriptRoot 'icon.png')
$pictures = @()
foreach ($n in 256, 64, 48, 32, 24, 16) {
    # Halve step by step first: one big reduction loses detail.
    $from = $art
    while ($from.Width -ge 2 * $n) {
        $half = New-Object Drawing.Bitmap $from, ([int]($from.Width / 2)), ([int]($from.Height / 2))
        if ($from -ne $art) { $from.Dispose() }
        $from = $half
    }
    $b = New-Object Drawing.Bitmap $n, $n
    $g = [Drawing.Graphics]::FromImage($b)
    $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'
    $g.DrawImage($from, 0, 0, $n, $n)
    $g.Dispose()
    if ($from -ne $art) { $from.Dispose() }
    $s = New-Object IO.MemoryStream
    $b.Save($s, [Drawing.Imaging.ImageFormat]::Png)
    $pictures += , @($n, $s.ToArray())
}
$o = New-Object IO.MemoryStream; $w = New-Object IO.BinaryWriter $o
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$pictures.Count)
$at = 6 + 16 * $pictures.Count
foreach ($p in $pictures) {
    $side = [byte]($p[0] -band 255)
    $w.Write($side); $w.Write($side); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$p[1].Length); $w.Write([uint32]$at)
    $at += $p[1].Length
}
foreach ($p in $pictures) { $w.Write([byte[]]$p[1]) }
[IO.File]::WriteAllBytes("$PSScriptRoot\launcher.ico", $o.ToArray())
