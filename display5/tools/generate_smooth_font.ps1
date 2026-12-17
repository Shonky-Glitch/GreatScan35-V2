param([string]$Target = (Join-Path $PSScriptRoot '../include/ui/SmoothFont.h'))
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
public static class SmoothFontGenerator {
    public static void Generate(string target) {
        var bytes = new List<byte>();
        var faces = new List<string>();
        for (int scale=1; scale<=7; ++scale) {
            using (var font = new Font("Arial Rounded MT Bold",scale*8+2,FontStyle.Regular,GraphicsUnit.Pixel))
            using (var bitmap = new Bitmap(128,128,PixelFormat.Format32bppArgb))
            using (var graphics = Graphics.FromImage(bitmap))
            using (var format = (StringFormat)StringFormat.GenericTypographic.Clone()) {
                if (font.Name!="Arial Rounded MT Bold") throw new Exception("Arial Rounded MT Bold is not installed.");
                graphics.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
                format.FormatFlags |= StringFormatFlags.MeasureTrailingSpaces | StringFormatFlags.NoClip;
                int lineHeight=(int)Math.Ceiling(font.GetHeight(graphics));
                var entries = new List<string>();
                for (int c=32; c<=126; ++c) {
                    graphics.Clear(Color.Black);
                    string text=((char)c).ToString();
                    int advance=(int)Math.Ceiling(graphics.MeasureString(text,font,1000,format).Width);
                    graphics.DrawString(text,font,Brushes.White,new PointF(4,4),format);
                    var data=bitmap.LockBits(new Rectangle(0,0,128,128),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                    var raw=new byte[data.Stride*128];Marshal.Copy(data.Scan0,raw,0,raw.Length);bitmap.UnlockBits(data);
                    int left=128,top=128,right=-1,bottom=-1;
                    for(int y=0;y<128;++y) for(int x=0;x<128;++x) if((raw[y*data.Stride+x*4+2]*15+127)/255>0) {
                        left=Math.Min(left,x);top=Math.Min(top,y);right=Math.Max(right,x);bottom=Math.Max(bottom,y);
                    }
                    int width=right<0?0:right-left+1,height=right<0?0:bottom-top+1;
                    if(width>96 || bottom-4>=lineHeight) throw new Exception("Glyph exceeds text cell: "+text);
                    entries.Add(String.Format(CultureInfo.InvariantCulture,"{{{0},{1},{2},{3},{4},{5}}}",bytes.Count,width,height,advance,width>0?left-4:0,height>0?top-4:0));
                    int pending=-1;
                    for(int y=top;y<=bottom;++y) for(int x=left;x<=right;++x) {
                        int alpha=(raw[y*data.Stride+x*4+2]*15+127)/255;
                        if(pending<0) pending=alpha;
                        else {bytes.Add((byte)((pending<<4)|alpha));pending=-1;}
                    }
                    if(pending>=0) bytes.Add((byte)(pending<<4));
                }
                faces.Add("{"+lineHeight+",{"+String.Join(",",entries)+"}}");
            }
        }
        var output = new StringBuilder();
        output.AppendLine("// Rasterized Arial Rounded MT Bold, 4-bit coverage at seven native sizes.");
        output.AppendLine("// Regenerate with tools/generate_smooth_font.ps1; no runtime font allocation.");
        output.AppendLine("#pragma once\n#include <stdint.h>\nnamespace SmoothFont {");
        output.AppendLine("struct Glyph { uint32_t offset; uint8_t width,height,advance; int8_t x,y; };");
        output.AppendLine("struct Font { uint8_t lineHeight; Glyph glyphs[95]; };");
        output.AppendLine("inline constexpr uint8_t alpha[] = {");
        for(int i=0;i<bytes.Count;++i) {output.Append(bytes[i]);output.Append(',');if(i%32==31)output.AppendLine();}
        output.AppendLine("\n};\ninline constexpr Font fonts[] = {"+String.Join(",\n",faces)+"};");
        output.AppendLine("inline const Font& font(uint8_t scale) {return fonts[(scale<1?1:scale>7?7:scale)-1];}");
        output.AppendLine("inline const Glyph& glyph(const Font& font,unsigned char c) {return font.glyphs[(c>=32 && c<=126?c:'?')-32];}\n}");
        File.WriteAllText(target,output.ToString(),Encoding.ASCII);
        Console.WriteLine("Generated {0} bytes of antialiased text glyphs.",bytes.Count);
    }
}
'@
[SmoothFontGenerator]::Generate([System.IO.Path]::GetFullPath($Target))
