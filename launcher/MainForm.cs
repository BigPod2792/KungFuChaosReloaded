// The launcher's window: set the game up from a disc image, choose the picture, play.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;

[assembly: AssemblyTitle("Kung Fu Chaos Reloaded")]
[assembly: AssemblyDescription("Builds and starts an unofficial PC port from your own disc image")]

namespace KfcLauncher
{
    /// <summary>settings.ini, shared with the game's own Extras screen: name=value lines.</summary>
    static class Ini
    {
        public static string Get(string key)
        {
            if (File.Exists(Paths.Settings))
                foreach (string l in File.ReadAllLines(Paths.Settings))
                {
                    int e = l.IndexOf('=');
                    if (e > 0 && l.Substring(0, e).Trim() == key) return l.Substring(e + 1).Trim();
                }
            return null;
        }

        /// <summary>Changes one line and keeps the others. null removes it.</summary>
        public static void Set(string key, string value)
        {
            List<string> o = new List<string>();
            if (File.Exists(Paths.Settings))
                foreach (string l in File.ReadAllLines(Paths.Settings))
                {
                    int e = l.IndexOf('=');
                    if (l.Trim().Length > 0 && !(e > 0 && l.Substring(0, e).Trim() == key)) o.Add(l);
                }
            if (value != null) o.Add(key + "=" + value);
            File.WriteAllLines(Paths.Settings, o.ToArray(), new UTF8Encoding(false));
        }
    }

    static class Game
    {
        public static string Log { get { return Path.Combine(Paths.Logs, "play.log"); } }

        public static Process Start()
        {
            Paths.Rotate(Log);
            Directory.CreateDirectory(Paths.Saves);
            Directory.CreateDirectory(Paths.Shaders);
            ProcessStartInfo i = new ProcessStartInfo(Paths.Exe);
            i.WorkingDirectory = Paths.Data;
            i.UseShellExecute = false;
            i.RedirectStandardOutput = true; i.RedirectStandardError = true;
            // The same settings as play.ps1, which says what each is for.
            string[] on = { "RECOMP_PB_EXEC", "RECOMP_PGRAPH_TRAP", "RECOMP_TITLE_KEVENTS", "RECOMP_AC97_READY", "RECOMP_HEAP_RECLAIM",
                "RECOMP_USB", "RECOMP_KEYBOARD", "RECOMP_FB_WINDOW", "RECOMP_FLIP_PACING", "RECOMP_DISPATCH_GATE", "RECOMP_GPU", "RECOMP_QUIET" };
            foreach (string k in on) i.EnvironmentVariables[k] = "1";
            i.EnvironmentVariables["RECOMP_PB_WALK"] = "dma";
            i.EnvironmentVariables["RECOMP_USB_PADS"] = "auto";
            i.EnvironmentVariables["RECOMP_VBLANK"] = "paced";
            i.EnvironmentVariables["RECOMP_WINDOW_SCALE"] = "2";
            i.EnvironmentVariables["RECOMP_KERNEL_LOG_BUDGET"] = "0";
            i.EnvironmentVariables["RECOMP_SHADER_CACHE"] = Paths.Shaders;
            i.EnvironmentVariables["RECOMP_SAVE_DIR"] = Paths.Saves;
            // The game reads the display setting itself; Big Picture never gets a window.
            if (MainForm.Display() != "fullscreen" && Environment.GetEnvironmentVariable("RECOMPLAUNCHER_MODE") == "bigpicture")
                i.EnvironmentVariables["RECOMP_FULLSCREEN"] = "1";
            Process p = new Process();
            p.StartInfo = i;
            StreamWriter log = new StreamWriter(Log, false, new UTF8Encoding(false));
            log.AutoFlush = true;
            DataReceivedEventHandler h = (s, e) => { if (e.Data != null) lock (log) log.WriteLine(e.Data); };
            p.OutputDataReceived += h; p.ErrorDataReceived += h;
            p.EnableRaisingEvents = true;
            p.Start();
            p.BeginOutputReadLine(); p.BeginErrorReadLine();
            return p;
        }
    }

    class MainForm : Form
    {
        // Black, glowing green and silver, after the BigPod Recomps logo and the first Xbox.
        static readonly Color Ground = Color.FromArgb(3, 8, 4), Field = Color.FromArgb(10, 28, 12), Edge = Color.FromArgb(46, 110, 30),
            Lime = Color.FromArgb(158, 240, 26), Green = Color.FromArgb(74, 176, 16),
            Silver = Color.FromArgb(232, 236, 232), Quiet = Color.FromArgb(158, 176, 158);

        readonly Label status = new Label(), step = new Label();
        readonly GlowButton main = new GlowButton(true), second = new GlowButton(false);
        readonly Bar bar = new Bar();
        readonly ComboBox res = new GlowCombo(), shape = new GlowCombo(), icons = new GlowCombo(), display = new GlowCombo(), language = new GlowCombo();
        static readonly string[] Displays = { "windowed", "borderless", "fullscreen" };

        // "fullscreen=1" is how v0.1.0 kept it.
        internal static string Display() { return (Ini.Get("display") ?? (Ini.Get("fullscreen") == "1" ? "borderless" : "windowed")).ToLowerInvariant(); }
        readonly Panel options = new Panel();
        Setup setup;
        bool closing, loading;
        float scale = 1;

        int Px(int v) { return (int)Math.Round(v * scale); }
        void Place(Control c, int x, int y, int w, int h) { c.AutoSize = false; c.SetBounds(Px(x), Px(y), Px(w), Px(h)); }

        class Bar : Control
        {
            double v;
            public Bar() { DoubleBuffered = true; }
            public double Value { get { return v; } set { v = Math.Max(0, Math.Min(1, value)); Invalidate(); } }
            protected override void OnPaint(PaintEventArgs e)
            {
                using (Brush a = new SolidBrush(Field), b = new LinearGradientBrush(new Rectangle(0, 0, Width, Height), Green, Lime, 0F))
                using (Pen p = new Pen(Edge))
                {
                    e.Graphics.FillRectangle(a, ClientRectangle);
                    e.Graphics.FillRectangle(b, 0, 0, (int)(Width * v), Height);
                    e.Graphics.DrawRectangle(p, 0, 0, Width - 1, Height - 1);
                }
            }
        }

        // Windows draws a list's border and arrow in its own grey: draw ours over them.
        class GlowCombo : ComboBox
        {
            protected override void WndProc(ref Message m)
            {
                base.WndProc(ref m);
                if (m.Msg != 0x000F) return;        // WM_PAINT
                int side = SystemInformation.VerticalScrollBarWidth + 2;
                using (Graphics g = Graphics.FromHwnd(Handle))
                using (Brush back = new SolidBrush(Field), arrow = new SolidBrush(Lime))
                using (Pen p = new Pen(Focused ? Lime : Edge))
                {
                    g.FillRectangle(back, Width - side, 1, side - 1, Height - 2);
                    g.SmoothingMode = SmoothingMode.AntiAlias;
                    float x = Width - side / 2F - 1, y = Height / 2F, a = side * 0.24F;
                    g.FillPolygon(arrow, new[] { new PointF(x - a, y - a / 2), new PointF(x + a, y - a / 2), new PointF(x, y + a * 0.7F) });
                    g.SmoothingMode = SmoothingMode.None;
                    g.DrawRectangle(p, 0, 0, Width - 1, Height - 1);
                }
            }
        }

        class GlowButton : Button
        {
            readonly bool strong;
            bool over, down;
            public GlowButton(bool strong)
            {
                this.strong = strong;
                SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.SupportsTransparentBackColor, true);
                BackColor = Color.Transparent;
                if (strong) Font = new Font("Segoe UI", 14F, FontStyle.Bold | FontStyle.Italic);
            }
            protected override void OnMouseEnter(EventArgs e) { over = true; Invalidate(); base.OnMouseEnter(e); }
            protected override void OnMouseLeave(EventArgs e) { over = down = false; Invalidate(); base.OnMouseLeave(e); }
            protected override void OnMouseDown(MouseEventArgs e) { down = true; Invalidate(); base.OnMouseDown(e); }
            protected override void OnMouseUp(MouseEventArgs e) { down = false; Invalidate(); base.OnMouseUp(e); }
            protected override void OnPaint(PaintEventArgs e)
            {
                Graphics g = e.Graphics;
                PaintParent(e);
                g.SmoothingMode = SmoothingMode.AntiAlias;
                // Slanted ends, like the letters of the logo.
                float slant = Height * 0.22F, w = Width - 2, h = Height - 2;
                PointF[] shape = { new PointF(1 + slant, 1), new PointF(w, 1), new PointF(w - slant, h), new PointF(1, h) };
                Color top = strong ? Lime : Field, bottom = strong ? Green : Ground;
                if (!Enabled) { top = Field; bottom = Ground; }
                else if (down) { Color t = top; top = bottom; bottom = t; }
                else if (over) { top = ControlPaint.Light(top, strong ? 0.5F : 0.1F); }
                using (Brush b = new LinearGradientBrush(new Rectangle(0, 0, Width, Height), top, bottom, 90F)) g.FillPolygon(b, shape);
                bool focus = Focused && ShowFocusCues;
                using (Pen p = new Pen(focus ? Silver : strong && Enabled ? Lime : Edge, focus ? 2.5F : 1.4F)) g.DrawPolygon(p, shape);
                TextRenderer.DrawText(g, Text, Font, ClientRectangle, !Enabled ? Quiet : strong ? Color.Black : Silver,
                    TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.SingleLine);
            }
            void PaintParent(PaintEventArgs e) { InvokePaintBackground(this, e); }
        }

        // The soft light and the sweeping arcs of the logo's background.
        protected override void OnPaintBackground(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            int w = ClientSize.Width, h = ClientSize.Height;
            if (w < 1 || h < 1) return;
            g.Clear(Ground);
            g.SmoothingMode = SmoothingMode.AntiAlias;
            Glow(g, new RectangleF(w * 0.50F, -h * 0.45F, w * 0.75F, h * 1.10F), 90);
            Glow(g, new RectangleF(-w * 0.40F, h * 0.45F, w * 0.80F, h * 1.00F), 70);
            Arc(g, new RectangleF(-w * 0.35F, -h * 1.30F, w * 1.75F, h * 2.26F), 20, 140);
            // Here and not in a control, so that the name can lie over its corner.
            g.InterpolationMode = InterpolationMode.HighQualityBicubic;
            g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            if (stamp != null) g.DrawImage(stamp, 164 * scale, 55 * scale, 160 * scale, 55 * scale);
        }

        static void Glow(Graphics g, RectangleF at, int strength)
        {
            using (GraphicsPath p = new GraphicsPath())
            {
                p.AddEllipse(at);
                using (PathGradientBrush b = new PathGradientBrush(p))
                {
                    b.CenterColor = Color.FromArgb(strength, 40, 150, 10);
                    b.SurroundColors = new[] { Color.FromArgb(0, 40, 150, 10) };
                    g.FillPath(b, p);
                }
            }
        }

        void Arc(Graphics g, RectangleF at, float from, float sweep)
        {
            foreach (int wide in new[] { 9, 4, 1 })
                using (Pen p = new Pen(Color.FromArgb(wide == 1 ? 120 : 16, 110, 220, 20), wide * scale)) g.DrawArc(p, at, from, sweep);
        }

        // "RELOADED", stamped beside the name as "Only on Xbox" was on the first Xbox's boxes.
        readonly Image stamp;

        public MainForm()
        {
            using (Stream p = Assembly.GetExecutingAssembly().GetManifestResourceStream("stamp.png")) stamp = new Bitmap(p);
            SuspendLayout();
            // Sizes below are for 96 dpi; Place() scales them. Fonts are in points and scale by themselves.
            AutoScaleMode = AutoScaleMode.None;
            using (Graphics g = CreateGraphics()) scale = g.DpiX / 96F;
            Text = "Kung Fu Chaos Reloaded";
            Font = new Font("Segoe UI", 10F);
            BackColor = Ground; ForeColor = Silver;
            DoubleBuffered = true;
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(Px(560), Px(516));
            Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            AllowDrop = true;

            // The name in the logo's two colours.
            Font big = new Font("Segoe UI Black", 25F, FontStyle.Italic);
            Label title = new Label { Text = "KUNG FU", Font = big, ForeColor = Silver, BackColor = Color.Transparent };
            Place(title, 26, 22, 300, 44);
            Label title2 = new Label { Text = "CHAOS", Font = big, ForeColor = Lime, BackColor = Color.Transparent };
            Place(title2, 26, 62, 300, 44);
            Label sub = new Label { Text = "Unofficial PC port. You supply the disc.", ForeColor = Quiet, BackColor = Color.Transparent };
            Place(sub, 32, 110, 300, 24);
            PictureBox logo = new PictureBox { SizeMode = PictureBoxSizeMode.Zoom, BackColor = Color.Transparent, AccessibleName = "BigPod Recomps" };
            using (Stream p = Assembly.GetExecutingAssembly().GetManifestResourceStream("logo.png")) logo.Image = new Bitmap(p);
            Place(logo, 330, 14, 212, 125);
            foreach (Control c in new Control[] { status, step, options }) c.BackColor = Color.Transparent;
            Place(status, 32, 150, 496, 66);
            Place(options, 32, 220, 496, 188);
            Place(step, 32, 238, 496, 24); step.ForeColor = Quiet;
            Place(bar, 32, 268, 496, 14); bar.AccessibleName = "Setup progress";

            Row("Resolution", res, 0, new object[] { "480p (original)", "1080p", "1440p", "4K" });
            Row("Aspect ratio", shape, 38, new object[] { "Automatic", "4:3 (original)", "16:9", "16:10" });
            Row("Button icons", icons, 76, new object[] { "Automatic", "PlayStation 5", "Modern Xbox", "Original Xbox" });
            Row("Display", display, 114, new object[] { "Windowed", "Borderless", "Full screen" });
            Row("Language", language, 152, new object[] { "Automatic", "English", "Fran\u00e7ais", "Deutsch" });

            Place(main, 32, 436, 340, 52);
            Place(second, 388, 436, 140, 52);
            Controls.AddRange(new Control[] { title, title2, sub, logo, status, options, step, bar, main, second });
            AcceptButton = main;

            res.SelectedIndexChanged += delegate { if (!loading) Ini.Set("resolution", new[] { "480p", "1080p", "1440p", "4K" }[res.SelectedIndex]); };
            shape.SelectedIndexChanged += delegate { if (!loading) Ini.Set("shape", new[] { null, "4:3", "16:9", "16:10" }[shape.SelectedIndex]); };
            icons.SelectedIndexChanged += delegate { if (!loading) Ini.Set("icons", new[] { null, "ps5", "xbox", "original" }[icons.SelectedIndex]); };
            display.SelectedIndexChanged += delegate { if (!loading) { Ini.Set("display", Displays[display.SelectedIndex]); Ini.Set("fullscreen", null); } };
            language.SelectedIndexChanged += delegate { if (!loading) Ini.Set("language", new[] { null, "english", "french", "german" }[language.SelectedIndex]); };
            main.Click += delegate { MainClick(); };
            second.Click += delegate { if (setup != null) { second.Enabled = false; setup.Cancel(); } else OpenFolder(); };
            DragEnter += (s, e) => { if (setup == null && !Paths.FilesCopied && e.Data.GetDataPresent(DataFormats.FileDrop)) e.Effect = DragDropEffects.Copy; };
            DragDrop += (s, e) => { string[] f = (string[])e.Data.GetData(DataFormats.FileDrop); BeginInvoke((Action)(() => UseDisc(f[0]))); };
            FormClosing += (s, e) =>
            {
                if (setup == null) return;
                e.Cancel = true;
                if (!closing && Ask("Setup is still running. Stop it and close?")) { closing = true; if (setup != null) setup.Cancel(); else Close(); }
            };
            ResumeLayout();
            Refresh2();
        }

        void Row(string text, ComboBox c, int y, object[] items)
        {
            Label l = new Label { Text = text, BackColor = Color.Transparent };
            Place(l, 0, y + 4, 140, 28);
            Place(c, 150, y, 220, 30);
            c.DropDownStyle = ComboBoxStyle.DropDownList; c.FlatStyle = FlatStyle.Flat;
            c.BackColor = Field; c.ForeColor = Silver; c.AccessibleName = text;
            c.DrawMode = DrawMode.OwnerDrawFixed; c.ItemHeight = Px(22);
            c.DrawItem += (o, e) =>
            {
                bool on = (e.State & DrawItemState.Selected) != 0;
                using (Brush b = new SolidBrush(on ? Green : Field)) e.Graphics.FillRectangle(b, e.Bounds);
                if (e.Index >= 0)
                    TextRenderer.DrawText(e.Graphics, c.Items[e.Index].ToString(), c.Font, e.Bounds, on ? Color.Black : Silver, TextFormatFlags.Left | TextFormatFlags.VerticalCenter);
            };
            c.Items.AddRange(items);
            options.Controls.Add(l); options.Controls.Add(c);
        }

        void Refresh2()
        {
            bool busy = setup != null, built = !busy && Paths.Built;
            options.Visible = built;
            step.Visible = bar.Visible = busy;
            main.Enabled = !busy; second.Enabled = true;
            second.Text = busy ? "Cancel" : "Open folder";
            if (busy)
            {
                main.Text = "Setting up...";
                status.Text = "Setting up the game. This happens once and takes a few minutes. You can keep using your PC.";
            }
            else if (built)
            {
                main.Text = "Play";
                status.Text = "Ready to play. You can also change these in the game, under Game Options > Extras.";
                loading = true;
                res.SelectedIndex = Math.Max(0, Array.IndexOf(new[] { "480p", "1080p", "1440p", "4k" }, (Ini.Get("resolution") ?? "1080p").ToLowerInvariant()));
                shape.SelectedIndex = Math.Max(0, Array.IndexOf(new[] { "", "4:3", "16:9", "16:10" }, Ini.Get("shape") ?? ""));
                icons.SelectedIndex = Math.Max(0, Array.IndexOf(new[] { "auto", "ps5", "xbox", "original" }, (Ini.Get("icons") ?? "auto").ToLowerInvariant()));
                display.SelectedIndex = Math.Max(0, Array.IndexOf(Displays, Display()));
                language.SelectedIndex = Math.Max(0, Array.IndexOf(new[] { "auto", "english", "french", "german" }, (Ini.Get("language") ?? "auto").ToLowerInvariant()));
                loading = false;
            }
            else if (Paths.FilesCopied)
            {
                main.Text = "Finish setup";
                status.Text = "The game has to be built again, because setup did not finish or the port was updated. Your saves and settings stay as they are.";
            }
            else
            {
                main.Text = "Choose disc image...";
                status.Text = "To set the game up, choose an image (.iso) of your own European Kung Fu Chaos disc, or drop it here. A folder with the files of the disc works too. Setup needs about 5 GB of space.";
            }
        }

        bool Ask(string q) { return MessageBox.Show(this, q, Text, MessageBoxButtons.YesNo, MessageBoxIcon.Question) == DialogResult.Yes; }
        void Tell(string m) { MessageBox.Show(this, m, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning); }
        void OpenFolder() { Process.Start("explorer.exe", "\"" + Paths.Data + "\""); }

        void MainClick()
        {
            if (Paths.Built) { Play(); return; }
            if (Paths.FilesCopied) { StartSetup(null); return; }
            using (OpenFileDialog d = new OpenFileDialog())
            {
                d.Title = "Choose your Kung Fu Chaos disc image";
                d.Filter = "Xbox disc images (*.iso;*.xiso)|*.iso;*.xiso|All files|*.*";
                if (d.ShowDialog(this) == DialogResult.OK) UseDisc(d.FileName);
            }
        }

        void UseDisc(string iso)
        {
            if (setup != null || Paths.FilesCopied) return;
            try { Cursor = Cursors.WaitCursor; Setup.CheckDisc(iso); }
            catch (UserError e) { Tell(e.Message); return; }
            catch (Exception e) { Tell("The disc image could not be read.\n\n" + e.Message); return; }
            finally { Cursor = Cursors.Default; }
            StartSetup(iso);
        }

        void StartSetup(string iso)
        {
            Exception bad = null;
            setup = new Setup((what, share) => BeginInvoke((Action)(() => { step.Text = what; bar.Value = share; })));
            step.Text = ""; bar.Value = 0;
            Refresh2();
            Thread t = new Thread(() =>
            {
                try { setup.Run(iso); } catch (Exception e) { bad = e; }
                BeginInvoke((Action)(() =>
                {
                    setup = null;
                    if (closing) { Close(); return; }
                    Refresh2();
                    if (bad is OperationCanceledException) return;
                    if (bad is UserError) Tell(bad.Message);
                    else if (bad != null) Tell("Setup failed.\n\n" + bad.Message + "\n\nThe details are in " + Paths.SetupLog);
                }));
            });
            t.IsBackground = true;
            t.Start();
        }

        void Play()
        {
            try
            {
                Process p = Game.Start();
                Hide();
                p.Exited += delegate
                {
                    p.WaitForExit();
                    int code = p.ExitCode;
                    BeginInvoke((Action)(() =>
                    {
                        Refresh2(); Show(); Activate();
                        if (code != 0) Tell(string.Format("The game stopped unexpectedly (code 0x{0:X8}).\n\nThe details are in {1}", code, Game.Log));
                    }));
                };
            }
            catch (Exception e) { Show(); Tell("The game could not be started.\n\n" + e.Message); }
        }
    }

    static class Program
    {
        [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
        [DllImport("kernel32.dll")] static extern bool AttachConsole(int pid);
        [DllImport("kernel32.dll")] static extern IntPtr GetStdHandle(int which);

        const int NotSetUp = 20;        // recomplauncher.json has the message

        // Without a window, for RecompLauncher and scripts:
        //   --setup [--game=<disc image or folder>]   sets the game up, or says it already is
        //   --play                                    starts the game
        [STAThread]
        static int Main(string[] args)
        {
            if (args.Length > 0 && args[0] == "--setup")
            {
                string copy = null;
                for (int i = 1; i < args.Length; i++)
                    if (args[i].StartsWith("--game=")) copy = args[i].Substring(7);
                    else if (args[i] == "--game" && i + 1 < args.Length) copy = args[++i];
                return SetupOnly(copy);
            }
            if (args.Length > 0 && args[0] == "--fetch-tools") { new Setup((what, share) => { }).FetchToolsOnly(); return 0; }
            if (args.Length > 0 && args[0] == "--play")
            {
                if (!Paths.Built) return NotSetUp;
                using (Process p = Game.Start()) { p.WaitForExit(); return p.ExitCode; }
            }
            SetProcessDPIAware();
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            if (!Writable())
            {
                MessageBox.Show("The launcher keeps the game in its own folder, and it cannot write there.\n\nMove the whole folder somewhere else, for example to Documents or another drive.",
                    "Kung Fu Chaos Reloaded", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return 1;
            }
            // Its name until v0.1.1: left over when this version is unpacked over an old one.
            try { File.Delete(Path.Combine(Paths.Root, "Kung Fu Chaos " + "Launcher.exe")); } catch (Exception) { }
            Application.Run(new MainForm());
            return 0;
        }

        static bool Writable()
        {
            try { string f = Path.Combine(Paths.Root, ".write-test"); File.WriteAllText(f, ""); File.Delete(f); return true; }
            catch (Exception) { return false; }
        }

        // Prints "progress <0 to 1> <text>" lines; the reason of a failure comes last.
        static int SetupOnly(string copy)
        {
            if (GetStdHandle(-11) == IntPtr.Zero) AttachConsole(-1);
            using (StreamWriter o = new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false)))
            {
                o.AutoFlush = true;
                object gate = new object();
                string last = null;
                int percent = -1;
                Action<string, double> say = (what, share) =>
                {
                    lock (gate)
                    {
                        if (what == last && (int)(share * 100) == percent) return;
                        last = what; percent = (int)(share * 100);
                        o.WriteLine(string.Format(CultureInfo.InvariantCulture, "progress {0:0.00} {1}", share, what));
                    }
                };
                try
                {
                    say("Checking your copy", 0.01);
                    if (copy != null)
                    {
                        try { Setup.CheckDisc(copy); }
                        catch (Exception e)
                        {
                            o.WriteLine("wrong-input game " + (e is UserError ? OneLine(e.Message) : "It could not be read: " + OneLine(e.Message)));
                            return 1;
                        }
                    }
                    if (Paths.Built) { o.WriteLine("progress 1 Already built"); return 0; }
                    new Setup((what, share) => say(what, Math.Max(0.01, Math.Min(0.99, share)))).Run(copy);
                    o.WriteLine("progress 1 Ready to play");
                    return 0;
                }
                catch (Exception e)
                {
                    o.WriteLine(e is UserError ? OneLine(e.Message) : "Setup failed: " + OneLine(e.Message) + " The details are in " + Paths.SetupLog);
                    return 1;
                }
            }
        }

        static string OneLine(string s) { return string.Join(" ", s.Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries)); }
    }
}
