param([string]$GeneratorDirectory = $PSScriptRoot)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$font = [System.Drawing.Font]::new('Arial Rounded MT Bold',72,[System.Drawing.FontStyle]::Regular,[System.Drawing.GraphicsUnit]::Pixel)
$format = [System.Drawing.StringFormat]::GenericTypographic
$output = [System.Text.StringBuilder]::new()
[void]$output.AppendLine('// Rasterized Arial Rounded MT Bold numerals. Regenerate with tools/generate_reading_font.ps1.')
[void]$output.AppendLine('#pragma once')
[void]$output.AppendLine('#include <stdint.h>')
[void]$output.AppendLine('namespace ReadingFont {')
[void]$output.AppendLine('struct Glyph { uint32_t offset; uint8_t width,height,advance; int8_t x,y; };')
$bytes = [System.Collections.Generic.List[byte]]::new()
$entries = [System.Collections.Generic.List[string]]::new()
foreach ($character in '0123456789.-:'.ToCharArray()) {
    $bitmap = [System.Drawing.Bitmap]::new(128,128)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.Clear([System.Drawing.Color]::Black)
    $graphics.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $advance = [int][Math]::Ceiling($graphics.MeasureString([string]$character,$font,1000,$format).Width)
    $graphics.DrawString([string]$character,$font,[System.Drawing.Brushes]::White,[System.Drawing.PointF]::new(4,4),$format)
    $left=128; $top=128; $right=0; $bottom=0
    for ($row=0;$row -lt 128;$row++) { for ($col=0;$col -lt 128;$col++) {
        if ($bitmap.GetPixel($col,$row).R -gt 0) {
            $left=[Math]::Min($left,$col); $top=[Math]::Min($top,$row)
            $right=[Math]::Max($right,$col); $bottom=[Math]::Max($bottom,$row)
        }
    }}
    $width=$right-$left+1; $height=$bottom-$top+1
    $entries.Add(('{{{0},{1},{2},{3},{4},{5}}}' -f $bytes.Count,$width,$height,$advance,($left-4),($top-4)))
    for ($row=$top;$row -le $bottom;$row++) { for ($col=$left;$col -le $right;$col++) { $bytes.Add($bitmap.GetPixel($col,$row).R) }}
    $graphics.Dispose(); $bitmap.Dispose()
}
[void]$output.AppendLine('static const uint8_t alpha[] = {')
for($index=0;$index -lt $bytes.Count;$index+=32) {
    $last=[Math]::Min($index+31,$bytes.Count-1)
    [void]$output.AppendLine((($bytes[$index..$last] | ForEach-Object { $_.ToString() }) -join ',') + ',')
}
[void]$output.AppendLine('};')
[void]$output.AppendLine('static const Glyph glyphs[] = {' + ($entries -join ',') + '};')
[void]$output.AppendLine('inline const Glyph* glyph(char c) { if(c>=''0'' && c<=''9'') return &glyphs[c-''0'']; if(c==''.'') return &glyphs[10]; if(c==''-'') return &glyphs[11]; if(c=='':'') return &glyphs[12]; return nullptr; }')
[void]$output.AppendLine('}')
$target=Join-Path $GeneratorDirectory '../include/ui/ReadingFont.h'
[System.IO.File]::WriteAllText($target,$output.ToString(),[System.Text.Encoding]::ASCII)
$font.Dispose()
Write-Output "Generated $($bytes.Count) bytes of antialiased numeric glyphs."
