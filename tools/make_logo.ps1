# Логотип лаунчера: берёт исходную картинку resources/logo_base.png (фиолетовый фон и белый куб)
# и дорисовывает траву сверху и воду из объёмных кубиков, которая стекает по грани и падает до края иконки.
# Сохраняет resources/logo.png (512x512) и resources/icon.ico (16..256) для exe.
# Запуск из папки проекта:  powershell -ExecutionPolicy Bypass -File tools\make_logo.ps1
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$root = Split-Path $PSScriptRoot -Parent
$base = Join-Path $root "resources\logo_base.png"

function Col([int]$r, [int]$g, [int]$b, [int]$a = 255) { [System.Drawing.Color]::FromArgb($a, $r, $g, $b) }
function Pt([double]$x, [double]$y) { New-Object System.Drawing.PointF([single]$x, [single]$y) }

# ---- геометрия куба на logo_base.png ----
$cT = @(255.5, 98)     # верхняя вершина
$cL = @(119, 177)      # левая
$cR = @(392, 177)      # правая
$cF = @(255.5, 256)    # передняя (низ верхней грани)
$cH = 156              # высота боковых граней

# Верхняя грань: a — к правой вершине, b — к левой (0..1)
function TopP([double]$a, [double]$b) {
    Pt ($cT[0] + $a * ($cR[0] - $cT[0]) + $b * ($cL[0] - $cT[0])) ($cT[1] + $a * ($cR[1] - $cT[1]) + $b * ($cL[1] - $cT[1]))
}
# Левая грань: s — от левой вершины к передней, t — вниз (0..1)
function LeftP([double]$s, [double]$t) {
    Pt ($cL[0] + $s * ($cF[0] - $cL[0])) ($cL[1] + $s * ($cF[1] - $cL[1]) + $t * $cH)
}
# Правая грань: s — от передней вершины к правой, t — вниз
function RightP([double]$s, [double]$t) {
    Pt ($cF[0] + $s * ($cR[0] - $cF[0])) ($cF[1] + $s * ($cR[1] - $cF[1]) + $t * $cH)
}

$src = [System.Drawing.Bitmap]::FromFile($base)
$bmp = New-Object System.Drawing.Bitmap 512, 512, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
$g.DrawImage($src, 0, 0, 512, 512)
$src.Dispose()

function FillPoly($color, $pts) {
    $br = New-Object System.Drawing.SolidBrush $color
    $g.FillPolygon($br, [System.Drawing.PointF[]]$pts)
    $br.Dispose()
}
function FillGrad($c1, $c2, $p1, $p2, $pts) {
    $br = New-Object System.Drawing.Drawing2D.LinearGradientBrush $p1, $p2, $c1, $c2
    $g.FillPolygon($br, [System.Drawing.PointF[]]$pts)
    $br.Dispose()
}

# ---- трава: шапка на верхней грани ----
$grassTop = @((TopP 0 0), (TopP 1 0), (TopP 1 1), (TopP 0 1))
FillGrad (Col 120 236 120) (Col 70 200 96) (TopP 0 0) (TopP 1 1) $grassTop

# Трава свисает с краёв боковых граней волнистым краем («капли»)
function GrassBand([string]$face, $c1, $c2) {
    $pts = New-Object System.Collections.Generic.List[System.Drawing.PointF]
    $steps = 160
    # капли травы: центр, длина, ширина (в долях грани)
    $drips = $(if ($face -eq "L") { @(@(0.10, 0.060, 0.040), @(0.25, 0.035, 0.030), @(0.68, 0.070, 0.040), @(0.88, 0.045, 0.035)) }
               else { @(@(0.14, 0.050, 0.035), @(0.36, 0.075, 0.040), @(0.60, 0.040, 0.030), @(0.84, 0.065, 0.040)) })
    for ($i = 0; $i -le $steps; $i++) {
        $s = $i / $steps
        if ($face -eq "L") { $pts.Add((LeftP $s 0)) } else { $pts.Add((RightP $s 0)) }
    }
    for ($i = $steps; $i -ge 0; $i--) {
        $s = $i / $steps
        # плавный край: базовая толщина, лёгкая волна и округлые капли
        $drop = 0.085 + 0.006 * [Math]::Sin($s * [Math]::PI * 6)
        foreach ($d in $drips) { $drop += $d[1] * [Math]::Exp(-[Math]::Pow(($s - $d[0]) / $d[2], 2)) }
        if ($face -eq "L") { $pts.Add((LeftP $s $drop)) } else { $pts.Add((RightP $s $drop)) }
    }
    if ($face -eq "L") { FillGrad $c1 $c2 (LeftP 0 0) (LeftP 0 0.2) $pts.ToArray() }
    else { FillGrad $c1 $c2 (RightP 0 0) (RightP 0 0.2) $pts.ToArray() }
}
GrassBand "L" (Col 92 214 104) (Col 64 186 86)
GrassBand "R" (Col 64 176 86) (Col 48 150 72)

# ---- вода: объёмные кубики (воксели), как блоки в майнкрафте ----
# 3D-координаты большого куба: x — к правой вершине, y — к левой, z — вниз (0 — верх, 1 — низ), всё в 0..1.
# Левая грань куба — плоскость y = 1, правая — x = 1.
function P3([double]$x, [double]$y, [double]$z) {
    Pt ($cT[0] + $x * ($cR[0] - $cT[0]) + $y * ($cL[0] - $cT[0])) ($cT[1] + $x * ($cR[1] - $cT[1]) + $y * ($cL[1] - $cT[1]) + $z * $cH)
}
function WNoise([int]$x, [int]$y, [int]$seed) {
    $h = ($x * 73856093) -bxor ($y * 19349663) -bxor ($seed * 83492791)
    $h = ($h -bxor ($h -shr 13)) * 1274126177
    return [Math]::Abs($h % 1000) / 1000.0
}
function Lighten($c, [double]$k) {
    Col ([Math]::Min(255, [int]($c.R * $k))) ([Math]::Min(255, [int]($c.G * $k))) ([Math]::Min(255, [int]($c.B * $k)))
}

$VS = 1.0 / 6          # размер кубика воды (1/6 ребра большого куба)
$hTop = 0.10           # толщина слоя воды на верхней грани
$wTop = Col 140 208 255
$wLeft = Col 78 160 250
$wRight = Col 50 120 228
$wEdge = Col 40 96 200 80

$vox = New-Object System.Collections.Generic.List[object]
function AddVox([double]$x, [double]$y, [double]$z, [double]$dx, [double]$dy, [double]$dz, [int]$seed) {
    $depth = ($x + $dx / 2) + ($y + $dy / 2) - ($z + $dz / 2)
    $vox.Add(@($x, $y, $z, $dx, $dy, $dz, $seed, $depth))
}

# Ручей по верхней грани: слой кубиков шириной 2 к переднему левому краю
$wx = @((2 * $VS), (3 * $VS))
$i = 0
foreach ($x in $wx) { foreach ($k in 1..5) { AddVox $x ($k * $VS) (-$hTop) $VS $VS $hTop ($i++) } }

# Падающий столб кубиков вдоль левой грани — до самого нижнего края иконки
foreach ($x in $wx) {
    $z = -$hTop
    while ($true) {
        AddVox $x 1 $z $VS $VS $VS ($i++)
        if ((P3 $x 1 $z).Y -gt 530) { break }
        $z += $VS
    }
}
# Брызги — маленькие кубики рядом с потоком
foreach ($d in @(@(0.13, 1.05, 1.30), @(0.70, 1.10, 1.55), @(0.20, 1.08, 1.85), @(0.66, 1.02, 2.05))) {
    AddVox $d[0] $d[1] $d[2] ($VS * 0.45) ($VS * 0.45) ($VS * 0.45) ($i++)
}

# Рисуем от дальних к ближним
$sorted = $vox | Sort-Object { $_[7] }
$edgePen = New-Object System.Drawing.Pen $wEdge, 1.6
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
foreach ($v in $sorted) {
    $x = $v[0]; $y = $v[1]; $z = $v[2]; $dx = $v[3]; $dy = $v[4]; $dz = $v[5]; $sd = $v[6]
    $k = 0.92 + 0.16 * (WNoise $sd 7 3)      # лёгкая разница оттенков между кубиками
    $top = @((P3 $x $y $z), (P3 ($x + $dx) $y $z), (P3 ($x + $dx) ($y + $dy) $z), (P3 $x ($y + $dy) $z))
    $lf = @((P3 $x ($y + $dy) $z), (P3 ($x + $dx) ($y + $dy) $z), (P3 ($x + $dx) ($y + $dy) ($z + $dz)), (P3 $x ($y + $dy) ($z + $dz)))
    $rf = @((P3 ($x + $dx) $y $z), (P3 ($x + $dx) ($y + $dy) $z), (P3 ($x + $dx) ($y + $dy) ($z + $dz)), (P3 ($x + $dx) $y ($z + $dz)))
    foreach ($face in @(@($lf, (Lighten $wLeft $k)), @($rf, (Lighten $wRight $k)), @($top, (Lighten $wTop $k)))) {
        $br = New-Object System.Drawing.SolidBrush $face[1]
        $pts = [System.Drawing.PointF[]]$face[0]
        $g.FillPolygon($br, $pts)
        $seam = New-Object System.Drawing.Pen $face[1], 1.2   # закрывает щели между гранями
        $g.DrawPolygon($seam, $pts)
        $seam.Dispose(); $br.Dispose()
        $g.DrawPolygon($edgePen, $pts)
    }
    # светлые полосы течения на передних гранях падающих кубиков
    if ($dz -ge $VS * 0.9 -and (WNoise $sd 13 7) -gt 0.35) {
        $f0 = 0.18 + 0.3 * (WNoise $sd 17 9)
        $st = New-Object System.Drawing.SolidBrush (Col 200 232 255 170)
        $g.FillPolygon($st, [System.Drawing.PointF[]]@((P3 ($x + $dx * $f0) ($y + $dy) $z), (P3 ($x + $dx * ($f0 + 0.14)) ($y + $dy) $z), (P3 ($x + $dx * ($f0 + 0.14)) ($y + $dy) ($z + $dz)), (P3 ($x + $dx * $f0) ($y + $dy) ($z + $dz))))
        $st.Dispose()
    }
    # блик на верхней грани
    if ((WNoise $sd 11 5) -gt 0.6) {
        $hl = New-Object System.Drawing.SolidBrush (Col 220 242 255 200)
        $g.FillPolygon($hl, [System.Drawing.PointF[]]@((P3 ($x + $dx * 0.2) ($y + $dy * 0.2) $z), (P3 ($x + $dx * 0.5) ($y + $dy * 0.2) $z), (P3 ($x + $dx * 0.5) ($y + $dy * 0.35) $z), (P3 ($x + $dx * 0.2) ($y + $dy * 0.35) $z)))
        $hl.Dispose()
    }
}
$g.Dispose()

# ---- сохранение ----
$bmp.Save((Join-Path $root "resources\logo.png"), [System.Drawing.Imaging.ImageFormat]::Png)

function Resized([int]$size) {
    $r = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $gr = [System.Drawing.Graphics]::FromImage($r)
    $gr.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $gr.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $gr.DrawImage($bmp, 0, 0, $size, $size)
    $gr.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $r.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $r.Dispose()
    return , $ms.ToArray()
}

# .ico из PNG-кадров
$sizes = @(16, 24, 32, 48, 64, 128, 256)
$frames = @(); foreach ($sz in $sizes) { $frames += , (Resized $sz) }
$ico = New-Object System.IO.MemoryStream
$w = New-Object System.IO.BinaryWriter $ico
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $sz = $sizes[$i]; $data = $frames[$i]
    $dim = $(if ($sz -ge 256) { 0 } else { $sz })
    $w.Write([byte]$dim); $w.Write([byte]$dim)
    $w.Write([byte]0); $w.Write([byte]0); $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]$data.Length); $w.Write([uint32]$offset)
    $offset += $data.Length
}
foreach ($data in $frames) { $w.Write([byte[]]$data) }
$w.Flush()
[System.IO.File]::WriteAllBytes((Join-Path $root "resources\icon.ico"), $ico.ToArray())
$bmp.Dispose()
"Готово: resources\logo.png и resources\icon.ico"
