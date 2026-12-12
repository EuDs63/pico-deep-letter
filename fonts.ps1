# Rasterize only the short lines in this scene. The generated table is linked
# into the library so the APK and both preview targets share the same letters.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$lines=@(
  '深  海  来  信',
  '掌心向上，接住一盏灯',
  '捏住指尖，牵引鱼群',
  '双手同时捏合，潜入深海',
  '双手同时捏合，回到房间',
  '你掌心的光，我在海底看见了。',
  '鲸落下的影子，正游过你的窗。',
  '下一次涨潮，我还会来。'
)
$w=1024
$h=96*$lines.Count
$image=[Drawing.Bitmap]::new($w,$h)
$g=[Drawing.Graphics]::FromImage($image)
$font=[Drawing.Font]::new('Microsoft YaHei',49,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$title=[Drawing.Font]::new('SimSun',64,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$style=[Drawing.StringFormat]::new()
$style.Alignment=$style.LineAlignment=[Drawing.StringAlignment]::Center
$g.TextRenderingHint=[Drawing.Text.TextRenderingHint]::AntiAliasGridFit
try {
    $g.Clear([Drawing.Color]::Black)
    for($i=0;$i -lt $lines.Count;$i++){
        $face=if($i -eq 0){$title}else{$font}
        $g.DrawString($lines[$i],$face,[Drawing.Brushes]::White,[Drawing.PointF]::new(512,48+96*$i),$style)
    }
    $bits=$image.LockBits([Drawing.Rectangle]::new(0,0,$w,$h),'ReadOnly','Format32bppArgb')
    $raw=[byte[]]::new(4*$w*$h)
    [Runtime.InteropServices.Marshal]::Copy($bits.Scan0,$raw,0,$raw.Length)
    $image.UnlockBits($bits)
    $list=[Collections.Generic.List[uint16]]::new()
    $run=0
    $prev=0
    for($i=0;$i -lt $raw.Length;$i+=4){
        if($prev -ne $raw[$i] -or $run -ge 255){
            $list.Add(256*$run+$prev)
            $run=0
            $prev=$raw[$i]
        }
        ++$run
    }
    $list.Add(256*$run+$prev)
    $null=New-Item -ItemType Directory -Force "$PSScriptRoot/build"
    $header="static constexpr unsigned short lettering[]={"+($list -join ',')+"};"
    [IO.File]::WriteAllText("$PSScriptRoot/build/lettering.h",$header)
} finally {
    $font.Dispose()
    $title.Dispose()
    $style.Dispose()
    $g.Dispose()
    $image.Dispose()
}
