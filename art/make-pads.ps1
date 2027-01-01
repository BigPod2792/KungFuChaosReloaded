# Draws the button icons and pad pictures for PlayStation and modern Xbox pads into
# art\pads. Everything here is drawn by this script: no game art and no logos.
# The original Xbox icons are the game's own, from the player's disc.
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;

public static class Pads
{
    const int Out = 1024, Big = 2048;       // drawn at twice the size, then reduced
    static Graphics g;
    static string kind;

    static Color C(int rgb) { return Color.FromArgb(255, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255); }
    static Color A(int a, Color c) { return Color.FromArgb(a, c); }

    static void Save(string file, Action draw) { Save(file, draw, 1); }

    static void Save(string file, Action draw, int flat)      // flat: width / height
    {
        using (Bitmap b = new Bitmap(Big, Big / flat, PixelFormat.Format32bppPArgb))
        using (Bitmap o = new Bitmap(Out, Out / flat, PixelFormat.Format32bppPArgb))
        {
            using (g = Graphics.FromImage(b))
            {
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.TextRenderingHint = TextRenderingHint.AntiAlias;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                draw();
            }
            using (Graphics h = Graphics.FromImage(o))
            {
                h.InterpolationMode = InterpolationMode.HighQualityBicubic;
                h.PixelOffsetMode = PixelOffsetMode.HighQuality;
                h.CompositingMode = CompositingMode.SourceCopy;
                h.DrawImage(b, 0, 0, Out, Out / flat);
            }
            using (Bitmap s = o.Clone(new Rectangle(0, 0, Out, Out / flat), PixelFormat.Format32bppArgb)) s.Save(file, ImageFormat.Png);
        }
    }

    // ---- shapes

    static RectangleF Box(float x, float y, float r) { return new RectangleF(x - r, y - r, 2 * r, 2 * r); }

    static void Ball(float x, float y, float r, Color top, Color bottom, Color rim, float rimWidth)
    {
        RectangleF q = Box(x, y, r);
        using (Brush b = new LinearGradientBrush(new RectangleF(q.X - 1, q.Y - 1, q.Width + 2, q.Height + 2), top, bottom, 90F)) g.FillEllipse(b, q);
        using (Pen p = new Pen(rim, rimWidth)) g.DrawEllipse(p, Box(x, y, r - rimWidth / 2));
    }

    static void Letter(string s, float x, float y, float size, Color c)
    {
        using (GraphicsPath p = new GraphicsPath())
        using (FontFamily f = new FontFamily("Segoe UI"))
        using (Brush b = new SolidBrush(c))
        {
            p.AddString(s, f, (int)FontStyle.Bold, size, new PointF(0, 0), StringFormat.GenericTypographic);
            RectangleF q = p.GetBounds();
            using (Matrix m = new Matrix()) { m.Translate(x - q.X - q.Width / 2, y - q.Y - q.Height / 2); p.Transform(m); }
            g.FillPath(b, p);
        }
    }

    static GraphicsPath Round(RectangleF r, float tl, float tr, float br, float bl)
    {
        GraphicsPath p = new GraphicsPath();
        p.AddArc(r.X, r.Y, 2 * tl, 2 * tl, 180, 90);
        p.AddArc(r.Right - 2 * tr, r.Y, 2 * tr, 2 * tr, 270, 90);
        p.AddArc(r.Right - 2 * br, r.Bottom - 2 * br, 2 * br, 2 * br, 0, 90);
        p.AddArc(r.X, r.Bottom - 2 * bl, 2 * bl, 2 * bl, 90, 90);
        p.CloseFigure();
        return p;
    }

    // Cross, circle, square and triangle in a circle of radius r about x, y.
    static void Symbol(char b, float x, float y, float r, float width, Color c)
    {
        using (Pen p = new Pen(c, width))
        {
            p.LineJoin = LineJoin.Round; p.StartCap = p.EndCap = LineCap.Round;
            float k = r * 0.44F;
            if (b == 'A') { g.DrawLine(p, x - k, y - k, x + k, y + k); g.DrawLine(p, x - k, y + k, x + k, y - k); }
            if (b == 'B') g.DrawEllipse(p, Box(x, y, r * 0.52F));
            if (b == 'X') g.DrawRectangle(p, x - k, y - k, 2 * k, 2 * k);
            if (b == 'Y') g.DrawPolygon(p, new[] { new PointF(x, y - r * 0.58F), new PointF(x + r * 0.54F, y + r * 0.34F), new PointF(x - r * 0.54F, y + r * 0.34F) });
        }
    }

    static Color Tint(char b)
    {
        if (kind == "xbox") return b == 'A' ? C(0x6BD62A) : b == 'B' ? C(0xFF4A3D) : b == 'X' ? C(0x35A7FF) : C(0xFFC81E);
        if (kind == "ps4") return b == 'A' ? C(0x8DB4F5) : b == 'B' ? C(0xFF6B6B) : b == 'X' ? C(0xF39AD0) : C(0x4FDDB0);
        return C(0x23262E);
    }

    // ---- the sheet: 4 x 4 cells, in the places of the game's own

    static float Cell = Big / 4F;

    static void Face(char b, float x, float y)
    {
        float r = Cell * 0.385F;
        if (kind == "ps5") Ball(x, y, r, C(0xFFFFFF), C(0xC9CED8), C(0x23262E), Cell * 0.030F);
        else Ball(x, y, r, C(0x4A4D55), C(0x15161A), C(0x08090B), Cell * 0.030F);
        if (kind == "xbox") Letter(b.ToString(), x, y, Cell * 0.60F, Tint(b));
        else Symbol(b, x, y, r, Cell * 0.075F, Tint(b));
    }

    static void Shoulder(string s, float x, float y, bool trigger, bool left)
    {
        float w = Cell * (trigger ? 0.66F : 0.80F), h = Cell * (trigger ? 0.80F : 0.52F), big = Cell * (trigger ? 0.30F : 0.24F), small = Cell * 0.08F;
        RectangleF q = new RectangleF(x - w / 2, y - h / 2, w, h);
        bool light = kind == "ps5";
        using (GraphicsPath p = Round(q, left ? big : small, left ? small : big, small, small))
        using (Brush b = new LinearGradientBrush(q, light ? C(0xFFFFFF) : C(0x4A4D55), light ? C(0xC9CED8) : C(0x15161A), 90F))
        using (Pen e = new Pen(light ? C(0x23262E) : C(0x08090B), Cell * 0.030F)) { g.FillPath(b, p); g.DrawPath(e, p); }
        Letter(s, x, y + (trigger ? Cell * 0.05F : 0), Cell * 0.42F, light ? C(0x23262E) : Color.White);
    }

    static void Plus(float x, float y)
    {
        float k = Cell * 0.10F;
        foreach (int pass in new[] { 0, 1 })
            using (Pen p = new Pen(pass == 0 ? C(0x101010) : Color.White, Cell * (pass == 0 ? 0.105F : 0.055F)))
            {
                p.StartCap = p.EndCap = LineCap.Round;
                g.DrawLine(p, x - k, y, x + k, y); g.DrawLine(p, x, y - k, x, y + k);
            }
    }

    static void Menu()      // the bar under the menus: 2 x 2 cells
    {
        Cell = Big / 2F;
        Face('X', Cell / 2, Cell / 2); Face('A', Cell / 2, Cell * 1.5F); Face('B', Cell * 1.5F, Cell * 1.5F);
    }

    static void Sheet()
    {
        Cell = Big / 4F;
        bool x = kind == "xbox";
        string l1 = x ? "LB" : "L1", r1 = x ? "RB" : "R1", l2 = x ? "LT" : "L2", r2 = x ? "RT" : "R2";
        Func<int, float> at = i => Cell * (i + 0.5F);
        Face('A', at(0), at(0)); Face('B', at(1), at(0)); Face('X', at(2), at(0)); Face('Y', at(3), at(0));
        Shoulder(l1, at(0), at(1), false, true); Shoulder(r1, at(1), at(1), false, false);
        Shoulder(l2, at(2), at(1), true, true); Shoulder(r2, at(3), at(1), true, false);
        Face('A', at(0), at(2)); Face('X', at(1), at(2)); Plus(Cell, at(2));
        Face('A', at(2), at(2)); Face('B', at(3), at(2)); Plus(Cell * 3, at(2));
        Face('B', at(0), at(3)); Face('Y', at(1), at(3)); Plus(Cell, at(3));
        Shoulder(l2, at(2), at(3), true, true); Shoulder(r2, at(3), at(3), true, false); Plus(Cell * 3, at(3));
    }

    // ---- the pad, in a square 1000 wide

    static GraphicsPath Mirror(PointF[] half)       // Beziers from the top middle to the bottom middle
    {
        GraphicsPath p = new GraphicsPath();
        p.AddBeziers(half);
        PointF[] back = new PointF[half.Length];
        for (int i = 0; i < half.Length; i++) back[i] = new PointF(1000 - half[half.Length - 1 - i].X, half[half.Length - 1 - i].Y);
        p.AddBeziers(back);
        p.CloseFigure();
        return p;
    }
    static PointF[] Pts(params float[] v)
    {
        PointF[] p = new PointF[v.Length / 2];
        for (int i = 0; i < p.Length; i++) p[i] = new PointF(v[2 * i], v[2 * i + 1]);
        return p;
    }
    static void Fill(GraphicsPath p, Color top, Color bottom, Color edge, float width)
    {
        RectangleF q = p.GetBounds(); q.Inflate(2, 2);
        using (Brush b = new LinearGradientBrush(q, top, bottom, 90F)) g.FillPath(b, p);
        if (width > 0) using (Pen e = new Pen(edge, width)) { e.LineJoin = LineJoin.Round; g.DrawPath(e, p); }
    }

    static void Stick(float x, float y, float r)
    {
        Ball(x, y, r * 1.22F, C(0x0C0D10), C(0x2A2C33), C(0x060708), 4);
        Ball(x, y, r, C(0x55585F), C(0x1B1C20), C(0x0A0B0D), 5);
        Ball(x, y, r * 0.70F, C(0x222429), C(0x43464E), C(0x15161A), 3);
    }

    static void Cross(float x, float y, float r, Color top, Color bottom, Color edge)
    {
        float t = r * 0.36F;
        using (GraphicsPath p = new GraphicsPath())
        {
            p.AddPolygon(Pts(x - t, y - r, x + t, y - r, x + t, y - t, x + r, y - t, x + r, y + t, x + t, y + t, x + t, y + r, x - t, y + r, x - t, y + t, x - r, y + t, x - r, y - t, x - t, y - t));
            Fill(p, top, bottom, edge, 6);
        }
    }

    static void PadFace(float x, float y, float d, float r)
    {
        foreach (char b in "ABXY")
        {
            float px = x + (b == 'B' ? d : b == 'X' ? -d : 0), py = y + (b == 'A' ? d : b == 'Y' ? -d : 0);
            if (kind == "ps5") { Ball(px, py, r, C(0xFFFFFF), C(0xD5D9E2), C(0x9AA0AC), 3); Symbol(b, px, py, r, 6, C(0x5A606C)); }
            else { Ball(px, py, r, C(0x3A3C43), C(0x101114), C(0x050506), 4); if (kind == "ps4") Symbol(b, px, py, r, 6, Tint(b)); else Letter(b.ToString(), px, py, r * 1.45F, Tint(b)); }
        }
    }

    static void PlayStation()
    {
        bool five = kind == "ps5";
        Color light = five ? C(0xFFFFFF) : C(0x3B3E46), dark = five ? C(0xC4CAD6) : C(0x14151A), edge = five ? C(0x7E8592) : C(0x050608);
        // Shoulder buttons behind the body
        foreach (int side in new[] { 0, 1 })
            using (GraphicsPath p = Round(new RectangleF(side == 0 ? 165 : 675, 128, 160, 90), 46, 46, 10, 10)) Fill(p, C(0x3A3D45), C(0x15161A), C(0x08090B), 5);
        using (GraphicsPath body = Mirror(Pts(500, 180, 400, 180, 330, 172, 250, 168, 150, 165, 105, 235, 75, 370, 45, 500, 12, 640, 22, 735, 32, 830, 130, 850, 185, 770, 230, 705, 250, 640, 320, 632, 390, 625, 440, 632, 500, 632)))
            Fill(body, light, dark, edge, 7);
        if (five)       // the dark middle that runs down to the sticks
            using (GraphicsPath p = Mirror(Pts(500, 430, 420, 430, 330, 430, 315, 420, 292, 440, 262, 500, 280, 560, 300, 625, 380, 628, 500, 628))) Fill(p, C(0x3A3D45), C(0x17181C), C(0x0A0B0D), 4);
        using (GraphicsPath t = Mirror(Pts(500, 192, 430, 192, 360, 192, 325, 192, 318, 192, 316, 200, 318, 215, 326, 300, 334, 345, 342, 390, 348, 412, 360, 418, 380, 418, 420, 418, 460, 418, 500, 418)))
            Fill(t, five ? C(0xF4F6FA) : C(0x2A2C33), five ? C(0xD3D8E2) : C(0x1C1D22), five ? C(0x9AA0AC) : C(0x07080A), 4);
        using (Brush b = new SolidBrush(C(0x3F8CFF)))       // the light bar
            if (five) { g.FillRectangle(b, 306, 215, 7, 120); g.FillRectangle(b, 687, 215, 7, 120); } else g.FillRectangle(b, 400, 178, 200, 9);
        foreach (int side in new[] { 0, 1 })                // Create/Share and Options
            using (GraphicsPath p = Round(new RectangleF(side == 0 ? 272 : 710, 205, 18, 52), 9, 9, 9, 9)) Fill(p, five ? C(0xD5D9E2) : C(0x565962), five ? C(0xAEB4C0) : C(0x33353C), edge, 3);
        Cross(200, 330, 76, five ? C(0xFFFFFF) : C(0x3A3C43), five ? C(0xD5D9E2) : C(0x101114), five ? C(0x9AA0AC) : C(0x050506));
        PadFace(800, 330, 66, 35);
        Stick(352, 520, 66); Stick(648, 520, 66);
    }

    static void Xbox()
    {
        foreach (int side in new[] { 0, 1 })
            using (GraphicsPath p = Round(new RectangleF(side == 0 ? 190 : 610, 118, 200, 95), side == 0 ? 60 : 20, side == 0 ? 20 : 60, 10, 10)) Fill(p, C(0x4A4D55), C(0x1B1C20), C(0x08090B), 5);
        using (GraphicsPath body = Mirror(Pts(500, 182, 440, 182, 410, 165, 340, 160, 230, 152, 165, 180, 130, 260, 80, 380, 30, 560, 25, 690, 22, 800, 80, 860, 150, 820, 225, 775, 250, 690, 320, 640, 370, 610, 430, 612, 500, 612)))
            Fill(body, C(0x4B4E57), C(0x17181C), C(0x050608), 7);
        Ball(500, 250, 36, C(0x6A6D75), C(0x33353C), C(0x0A0B0D), 4);       // the guide button, left plain
        foreach (int side in new[] { 0, 1 }) Ball(side == 0 ? 425 : 575, 335, 19, C(0x2A2C33), C(0x101114), C(0x050506), 3);
        using (GraphicsPath p = Round(new RectangleF(480, 372, 40, 24), 11, 11, 11, 11)) Fill(p, C(0x2A2C33), C(0x101114), C(0x050506), 3);
        Stick(255, 325, 66); Stick(620, 505, 66);
        Ball(380, 505, 82, C(0x25272C), C(0x3A3C43), C(0x0A0B0D), 4);
        Cross(380, 505, 66, C(0x5A5D66), C(0x24262B), C(0x08090B));
        PadFace(748, 325, 70, 37);
    }

    // ---- "wiggle free": a stick to the left, the middle or the right, and the face buttons.
    // 2000 x 1000. As the game has its own: lying flat, seen from above at an angle.

    // A thing of height `thick` standing on x, y, its round top tilted away; `top` draws that about 0, 0.
    static void Lying(float x, float y, float r, float flat, float thick, Color side, Color edge, Action top)
    {
        GraphicsState s = g.Save();
        g.TranslateTransform(x, y);
        float h = r * flat;
        using (GraphicsPath p = new GraphicsPath())
        {
            p.AddArc(-r, -h, 2 * r, 2 * h, 180, 180); p.AddArc(-r, thick - h, 2 * r, 2 * h, 0, 180); p.CloseFigure();
            using (Brush b = new LinearGradientBrush(new RectangleF(-r - 1, 0, 2 * r + 2, 10), A(255, edge), side, 0F))
            {
                ((LinearGradientBrush)b).SetBlendTriangularShape(0.45F);
                g.FillPath(b, p);
            }
            using (Pen e = new Pen(edge, 13)) g.DrawPath(e, p);
        }
        g.ScaleTransform(1, flat);
        top();
        g.Restore(s);
    }

    static void Wiggle(int step)
    {
        float up = step == 2 ? 20 : 0, capX = step == 1 ? 290 : step == 3 ? 540 : 415, capY = step == 2 ? 290 : 335;
        bool light = kind == "ps5";
        Color edge = C(0x08090B);
        Lying(415, 690, 225, 0.68F, 34, C(0x4A4D55), edge, () =>
        {
            Ball(0, 0, 225, C(0x2A2C33), C(0x7A7D86), edge, 13);
            Ball(0, 0, 135, C(0x08090B), C(0x1B1C20), edge, 6);
        });
        using (Pen p = new Pen(edge, 112)) { p.StartCap = p.EndCap = LineCap.Round; g.DrawLine(p, 415, 680, capX, capY); }
        using (Pen p = new Pen(C(0x4A4D55), 86)) { p.StartCap = p.EndCap = LineCap.Round; g.DrawLine(p, 415, 680, capX, capY); }
        using (Pen p = new Pen(C(0x7A7D86), 22)) { p.StartCap = p.EndCap = LineCap.Round; g.DrawLine(p, 415, 660, capX + 4, capY + 40); }
        GraphicsState s = g.Save();
        g.TranslateTransform(capX, capY); g.RotateTransform(step == 1 ? -30 : step == 3 ? 30 : 0);
        Lying(0, -18, 228, 0.58F, 36, C(0x3A3D45), edge, () =>
        {
            Ball(0, 0, 228, C(0x6A6D75), C(0x33353C), edge, 13);
            Ball(0, 0, 150, C(0x24262B), C(0x5A5D66), C(0x15161A), 6);
        });
        g.Restore(s);
        foreach (char b in "YXBA")
        {
            char c = b;
            float x = 1375 + (b == 'B' ? 392 : b == 'X' ? -392 : 0), y = 490 - up + (b == 'A' ? 178 : b == 'Y' ? -178 : 0), r = 196;
            Lying(x, y, r, 0.72F, 46, light ? C(0xA4ABB8) : C(0x3A3D45), light ? C(0x23262E) : edge, () =>
            {
                if (light) Ball(0, 0, r, C(0xFFFFFF), C(0xD3D8E2), C(0x23262E), 13); else Ball(0, 0, r, C(0x565962), C(0x1B1C20), edge, 13);
                if (kind == "xbox") Letter(c.ToString(), 0, 0, 310, Tint(c)); else Symbol(c, 0, 0, r, 38, Tint(c));
            });
        }
    }

    public static void All(string folder)
    {
        foreach (string k in new[] { "ps5", "ps4", "xbox" })
        {
            kind = k;
            Save(folder + "\\buttons_" + k + ".png", Sheet);
            Save(folder + "\\menu_" + k + ".png", Menu);
            Save(folder + "\\pad_" + k + ".png", () => { g.ScaleTransform(Big / 1000F, Big / 1000F); if (kind == "xbox") Xbox(); else PlayStation(); });
            for (int i = 1; i <= 3; i++) { int step = i; Save(folder + "\\wiggle" + i + "_" + k + ".png", () => { g.ScaleTransform(Big / 2000F, Big / 2000F); Wiggle(step); }, 2); }
        }
    }
}
'@
$to = "$PSScriptRoot\pads"
New-Item -ItemType Directory -Force $to | Out-Null
[Pads]::All($to)
Get-ChildItem $to | ForEach-Object { '{0}: {1:N0} KB' -f $_.Name, ($_.Length / 1KB) }
