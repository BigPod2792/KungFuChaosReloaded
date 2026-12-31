// Turns the player's disc image into the game: checks the disc, fetches the build
// tools, copies the files, translates the disc's program to C and compiles it.
// Nothing from the disc comes with the launcher and nothing is sent anywhere.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace KfcLauncher
{
    static class Paths
    {
        public static readonly string Root = AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
        // Everything we write: RecompLauncher names a place, otherwise the launcher's own folder.
        public static readonly string Data = DataFolder();
        static string DataFolder()
        {
            string d = Environment.GetEnvironmentVariable("RECOMPLAUNCHER_DATA");
            return string.IsNullOrEmpty(d) ? Root : Path.GetFullPath(d).TrimEnd('\\');
        }
        public static string Port { get { return Path.Combine(Root, "port"); } }
        public static string Toolkit { get { return Path.Combine(Root, "toolkit"); } }
        public static string Tools { get { return Path.Combine(Root, "tools"); } }
        public static string Game { get { return Path.Combine(Data, "game"); } }
        public static string Work { get { return Path.Combine(Data, "build"); } }
        public static string Logs { get { return Path.Combine(Data, "logs"); } }
        public static string Saves { get { return Path.Combine(Data, "saves"); } }
        public static string Shaders { get { return Path.Combine(Data, "cache", "shaders"); } }
        public static string Settings { get { return Path.Combine(Data, "settings.ini"); } }
        public static string Exe { get { return Path.Combine(Work, "out", "kungfuchaos.exe"); } }
        public static string SetupLog { get { return Path.Combine(Logs, "setup.log"); } }
        static string CopiedMark { get { return Path.Combine(Game, ".copied"); } }
        static string BuiltMark { get { return Path.Combine(Work, ".built"); } }

        /// <summary>Makes way for a new log and keeps the two before it.</summary>
        public static void Rotate(string log)
        {
            Directory.CreateDirectory(Logs);
            string stem = Path.Combine(Logs, Path.GetFileNameWithoutExtension(log));
            try
            {
                if (File.Exists(stem + ".2.log")) File.Delete(stem + ".2.log");
                if (File.Exists(stem + ".1.log")) File.Move(stem + ".1.log", stem + ".2.log");
                if (File.Exists(log)) File.Move(log, stem + ".1.log");
            }
            catch (IOException) { }
        }

        /// <summary>Changes with every release of the port: a new one means a new build.</summary>
        public static string Version
        {
            get { string f = Path.Combine(Port, "version.txt"); return File.Exists(f) ? File.ReadAllText(f).Trim() : "dev"; }
        }
        public static bool FilesCopied { get { return File.Exists(CopiedMark) && File.Exists(Path.Combine(Game, "default.xbe")); } }
        public static bool Built
        {
            get { return FilesCopied && File.Exists(Exe) && File.Exists(BuiltMark) && File.ReadAllText(BuiltMark) == Version; }
        }
        public static void MarkCopied() { File.WriteAllText(CopiedMark, "ok"); }
        public static void ClearCopied() { if (File.Exists(CopiedMark)) File.Delete(CopiedMark); }
        public static void MarkBuilt() { File.WriteAllText(BuiltMark, Version); }
        public static void ClearBuilt() { if (File.Exists(BuiltMark)) File.Delete(BuiltMark); }
    }

    class Tool
    {
        public string Name, Folder, Check, Url, Sha256;
        public bool DropTop;        // the archive holds one folder: leave it out
        public int MB;
        public bool Present { get { return File.Exists(Path.Combine(Paths.Tools, Folder, Check)); } }
    }

    class Setup
    {
        // default.xbe of Kung Fu Chaos (Europe) (En,Fr,De). The port names addresses in
        // this one program, so another release cannot work.
        const string XbeSha256 = "b3cbcf677108230135cbee6c55dcc72a9baf159f143d0e20c228702ac1a3f3d1";

        // Unmodified downloads from their makers, pinned by checksum.
        static readonly Tool[] Tools = {
            new Tool { Name = "Python", Folder = "python", Check = "python.exe", MB = 10,
                Url = "https://www.python.org/ftp/python/3.13.4/python-3.13.4-embed-amd64.zip",
                Sha256 = "514ca14ec356ecb7749a7c0a1ef1eac9fd9c67d57af4812cb1f0822b0d3a85e8" },
            new Tool { Name = "Capstone", Folder = "pylib", Check = "capstone\\__init__.py", MB = 1,
                Url = "https://files.pythonhosted.org/packages/50/e6/6f06fdb6a9ed32b2f7cd9c036b92d5324112c3ef7080f2c71efc367d40dd/capstone-5.0.9-py3-none-win_amd64.whl",
                Sha256 = "732cedbbb56d42e723f14d7af6387f1454194a820b4b96b56d1e53f865ef85d0" },
            new Tool { Name = "Ninja", Folder = "ninja", Check = "ninja.exe", MB = 1,
                Url = "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip",
                Sha256 = "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65" },
            new Tool { Name = "CMake", Folder = "cmake", Check = "bin\\cmake.exe", DropTop = true, MB = 54,
                Url = "https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-windows-x86_64.zip",
                Sha256 = "146cb18047db605762c0ac1297fc52236d6d03ac0b866a40bbd680534d96d01d" },
            new Tool { Name = "C compiler", Folder = "llvm", Check = "bin\\x86_64-w64-mingw32-clang.exe", DropTop = true, MB = 182,
                Url = "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip",
                Sha256 = "3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797" },
            new Tool { Name = "SDL", Folder = "sdl2", Check = "lib\\x64\\SDL2.lib", DropTop = true, MB = 7,
                Url = "https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-devel-2.32.10-VC.zip",
                Sha256 = "af347939395a58b365846aaea27391e69f9ec9d4dd650d6ac40802159b418a6e" },
        };

        const long BuildRoom = 3L << 29;    // C code, objects and some to spare

        readonly Action<string, double> report;     // step, share done of the whole
        readonly object gate = new object();
        volatile bool cancel;
        Process running;
        StreamWriter log;

        public Setup(Action<string, double> report) { this.report = report; }

        public void Cancel()
        {
            cancel = true;
            lock (gate) if (running != null) KillTree(running);
        }

        // Ends a tool we started together with what it started.
        static void KillTree(Process p)
        {
            try
            {
                if (p.HasExited) return;
                ProcessStartInfo i = new ProcessStartInfo("taskkill.exe", "/T /F /PID " + p.Id);
                i.CreateNoWindow = true; i.UseShellExecute = false;
                Process.Start(i).WaitForExit(10000);
            }
            catch (Exception) { }
        }

        void Stop() { if (cancel) throw new OperationCanceledException(); }
        void Log(string s) { lock (log) log.WriteLine(s); }

        /// <summary>Checks a disc image quickly. Throws UserError if it cannot be used.</summary>
        public static void CheckDisc(string iso)
        {
            using (Disc d = new Disc(iso)) CheckDisc(d);
        }

        static void CheckDisc(Disc d)
        {
            DiscFile x = d.Find("default.xbe");
            if (x == null || x.Size > (64 << 20)) throw new UserError("There is no Xbox game in this copy.");
            if (d.Sha256(x) != XbeSha256)
                throw new UserError("This is not a supported disc.\n\nThe port needs an unmodified copy of the European release of Kung Fu Chaos (English, French, German).");
        }

        /// <summary>Does whatever is still missing. iso may be null once the files are copied.</summary>
        public void Run(string iso)
        {
            Paths.Rotate(Paths.SetupLog);
            using (log = new StreamWriter(Paths.SetupLog, false, new UTF8Encoding(false)))
            {
                log.AutoFlush = true;
                Log("port " + Paths.Version + ", " + Environment.OSVersion + ", " + Environment.ProcessorCount + " threads");
                try
                {
                    Paths.ClearBuilt();
                    if (!Paths.FilesCopied)
                    {
                        if (iso == null) throw new UserError("Choose your copy of the disc first.");
                        report("Checking your copy", 0);
                        using (Disc d = new Disc(iso))
                        {
                            CheckDisc(d);
                            CheckRoom(d.TotalSize + BuildRoom);
                            FetchTools(0.01, 0.30);
                            Paths.ClearCopied();
                            d.Extract(Paths.Game, p => report("Copying the game from your copy", 0.30 + 0.15 * p), () => cancel);
                            Paths.MarkCopied();
                        }
                    }
                    else
                    {
                        CheckRoom(BuildRoom / 3);
                        FetchTools(0.01, 0.45);
                    }
                    Translate(0.45, 0.70);
                    Compile(0.70, 1.0);
                    Paths.MarkBuilt();
                    Log("done");
                }
                catch (Exception e)
                {
                    if (cancel) { Log("cancelled"); throw new OperationCanceledException(); }
                    Log(e.ToString());
                    throw;
                }
            }
        }

        static void CheckRoom(long need)
        {
            DriveInfo d = new DriveInfo(Path.GetPathRoot(Paths.Data));
            if (d.AvailableFreeSpace < need)
                throw new UserError(string.Format("Not enough free space on drive {0} Setup needs about {1:0.0} GB.", d.Name, need / 1073741824.0));
        }

        // ---- build tools

        // A release brings the tools along (package.ps1 calls this); a build from the source
        // tree without them fetches them here.
        public void FetchToolsOnly()
        {
            Directory.CreateDirectory(Paths.Logs);
            using (log = new StreamWriter(Paths.SetupLog, false, new UTF8Encoding(false))) FetchTools(0, 1);
        }

        void FetchTools(double from, double to)
        {
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
            int all = 0, done = 0;
            foreach (Tool t in Tools) if (!t.Present) all += t.MB;
            foreach (Tool t in Tools)
            {
                if (t.Present) continue;
                int before = done;
                string zip = Path.Combine(Paths.Tools, t.Folder + ".zip"), folder = Path.Combine(Paths.Tools, t.Folder), part = folder + ".part";
                Directory.CreateDirectory(Paths.Tools);
                Log("fetch " + t.Url);
                Fetch(t, zip, p => report("Downloading build tools: " + t.Name, from + (to - from) * (before + 0.7 * t.MB * p) / all));
                report("Unpacking build tools: " + t.Name, from + (to - from) * (before + 0.7 * t.MB) / all);
                if (Directory.Exists(part)) Directory.Delete(part, true);
                Unpack(t, zip, part);
                if (Directory.Exists(folder)) Directory.Delete(folder, true);
                Directory.Move(part, folder);
                File.Delete(zip);
                if (!t.Present) throw new Exception(t.Name + " unpacked without " + t.Check);
                done += t.MB;
            }
        }

        void Fetch(Tool t, string to, Action<double> progress)
        {
            try
            {
                HttpWebRequest q = (HttpWebRequest)WebRequest.Create(t.Url);
                q.UserAgent = "launcher";
                q.Timeout = 30000;
                using (WebResponse r = q.GetResponse())
                using (Stream s = r.GetResponseStream())
                using (FileStream o = new FileStream(to, FileMode.Create, FileAccess.Write))
                using (SHA256 h = SHA256.Create())
                {
                    byte[] b = new byte[1 << 16];
                    long n = 0;
                    int got;
                    while ((got = s.Read(b, 0, b.Length)) > 0)
                    {
                        Stop();
                        o.Write(b, 0, got);
                        h.TransformBlock(b, 0, got, null, 0);
                        n += got;
                        if (r.ContentLength > 0) progress((double)n / r.ContentLength);
                    }
                    h.TransformFinalBlock(b, 0, 0);
                    string sum = Disc.Hex(h.Hash);
                    if (sum != t.Sha256)
                        throw new UserError("The download of " + t.Name + " does not match its known checksum, so it was not used. Try again later.");
                }
            }
            catch (WebException e)
            {
                Log(e.ToString());
                throw new UserError("Could not download " + t.Name + ".\n\nCheck the internet connection and try again.\n(" + e.Message + ")");
            }
            catch (IOException e)
            {
                Log(e.ToString());
                throw new UserError("The download of " + t.Name + " was interrupted. Try again.\n(" + e.Message + ")");
            }
        }

        void Unpack(Tool t, string zip, string folder)
        {
            string top = Path.GetFullPath(folder) + "\\";
            Directory.CreateDirectory(folder);
            using (ZipArchive z = ZipFile.OpenRead(zip))
                foreach (ZipArchiveEntry e in z.Entries)
                {
                    Stop();
                    string name = e.FullName.Replace('/', '\\');
                    if (t.DropTop) { int cut = name.IndexOf('\\'); if (cut < 0) continue; name = name.Substring(cut + 1); }
                    if (name.Length == 0) continue;
                    string to = Path.GetFullPath(Path.Combine(folder, name));
                    if (!to.StartsWith(top, StringComparison.OrdinalIgnoreCase)) throw new Exception("unsafe name in archive: " + name);
                    if (name.EndsWith("\\")) { Directory.CreateDirectory(to); continue; }
                    Directory.CreateDirectory(Path.GetDirectoryName(to));
                    e.ExtractToFile(to, true);
                }
        }

        // ---- the disc's program to C, and C to the game

        static string Q(string s) { return "\"" + s + "\""; }

        void Translate(double from, double to)
        {
            string a = Path.Combine(Paths.Work, "analysis"), xbe = Q(Path.Combine(Paths.Game, "default.xbe"));
            string dis = Path.Combine(a, "disasm"), ids = Path.Combine(a, "func_id"), abi = Path.Combine(a, "abi");
            string gen = Path.Combine(Paths.Work, "gen");
            Directory.CreateDirectory(a);
            if (Directory.Exists(gen)) Directory.Delete(gen, true);
            Directory.CreateDirectory(gen);

            // The embeddable Python looks only where this file says.
            string pth = Path.Combine(Paths.Tools, "python", "python313._pth"), want = "python313.zip\r\n.\r\n..\\pylib\r\n..\\..\\toolkit\r\n";
            if (!File.Exists(pth) || File.ReadAllText(pth) != want) File.WriteAllText(pth, want);

            string[][] steps = {
                new[] { "Reading the game's program", "0.05", "tools.xbe_parser " + xbe + " --json " + Q(Path.Combine(Paths.Game, "default_analysis.json")) },
                new[] { "Taking the game's program apart", "0.45", "tools.disasm " + xbe + " -o " + Q(dis) + " --seed-functions " + Q(Path.Combine(Paths.Port, "seeds.json")) },
                new[] { "Finding known functions", "0.10", "tools.func_id " + xbe + " --functions " + Q(Path.Combine(dis, "functions.json")) + " --strings " + Q(Path.Combine(dis, "strings.json")) + " --xrefs " + Q(Path.Combine(dis, "xrefs.json")) + " -o " + Q(ids) },
                new[] { "Working out how functions are called", "0.10", "tools.abi_analysis " + xbe + " --disasm-dir " + Q(dis) + " --func-id-dir " + Q(ids) + " --output-dir " + Q(abi) },
                new[] { "Translating the game to C", "0.30", "tools.recomp " + xbe + " --all --split 250 --game-name " + Q("Kung Fu Chaos") + " --disasm-dir " + Q(dis) + " --func-id-dir " + Q(ids) + " --abi-dir " + Q(abi) + " -o " + Q(Path.Combine(a, "recomp")) + " --gen-dir " + Q(gen) + " --exclude-manual " + Q(Path.Combine(Paths.Port, "src", "recomp_manual.c")) },
            };
            double at = from;
            foreach (string[] s in steps)
            {
                report(s[0], at);
                RunTool(s[0], Path.Combine(Paths.Tools, "python", "python.exe"), "-B -m " + s[2], Paths.Toolkit, null);
                at += (to - from) * double.Parse(s[1], System.Globalization.CultureInfo.InvariantCulture);
            }
        }

        /// <summary>Dates our files now, once per release. A zip keeps times without a zone, so west of
        /// where it was made they lie in the future and the build starts over for ever; and files older
        /// than an earlier build would not be compiled again.</summary>
        void FreshDates()
        {
            string mark = Path.Combine(Paths.Work, ".dated");
            if (File.Exists(mark) && File.ReadAllText(mark) == Paths.Version) return;
            DateTime now = DateTime.UtcNow;
            foreach (string dir in new[] { Paths.Port, Paths.Toolkit, Paths.Tools })
                foreach (string f in Directory.GetFiles(dir, "*", SearchOption.AllDirectories))
                    try { File.SetLastWriteTimeUtc(f, now); }
                    catch (UnauthorizedAccessException) { }
                    catch (IOException) { }
            File.WriteAllText(mark, Paths.Version);
        }

        void Compile(double from, double to)
        {
            string cmake = Path.Combine(Paths.Tools, "cmake", "bin", "cmake.exe"), o = Path.Combine(Paths.Work, "out");
            report("Preparing to compile", from);
            FreshDates();
            // A folder that was moved or built by another release starts afresh.
            string cache = Path.Combine(o, "CMakeCache.txt");
            if (File.Exists(cache)) File.Delete(cache);
            RunTool("configure", cmake, "-S " + Q(Paths.Port) + " -B " + Q(o) + " -G Ninja -DCMAKE_BUILD_TYPE=Release"
                + " -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang"
                + " -DXBOXRECOMP_DIR=" + Q(Paths.Toolkit.Replace('\\', '/'))
                + " -DXBOXRECOMP_SDL2_DIR=" + Q(Path.Combine(Paths.Tools, "sdl2").Replace('\\', '/'))
                + " -DKFC_GEN_DIR=" + Q(Path.Combine(Paths.Work, "gen").Replace('\\', '/')), Paths.Work, null);
            Regex step = new Regex(@"^\[(\d+)/(\d+)\]");
            RunTool("compile", cmake, "--build " + Q(o), Paths.Work, line =>
            {
                Match m = step.Match(line);
                if (m.Success) report("Compiling the game", from + (to - from) * int.Parse(m.Groups[1].Value) / int.Parse(m.Groups[2].Value));
            });
        }

        void RunTool(string what, string exe, string args, string dir, Action<string> line)
        {
            Stop();
            Stopwatch w = Stopwatch.StartNew();
            Log("=== " + what + ": " + exe + " " + args);
            ProcessStartInfo i = new ProcessStartInfo(exe, args);
            i.WorkingDirectory = dir;
            i.UseShellExecute = false; i.CreateNoWindow = true;
            i.RedirectStandardOutput = true; i.RedirectStandardError = true;
            // Only our own tools, so that a compiler on the player's PC cannot get in the way.
            string sys = Environment.GetFolderPath(Environment.SpecialFolder.System);
            i.EnvironmentVariables["PATH"] = Path.Combine(Paths.Tools, "llvm", "bin") + ";" + Path.Combine(Paths.Tools, "ninja") + ";" + sys + ";" + Path.GetDirectoryName(sys);
            foreach (string v in new[] { "CC", "CFLAGS", "LDFLAGS", "CMAKE_GENERATOR", "CMAKE_TOOLCHAIN_FILE", "PYTHONHOME", "PYTHONPATH" })
                i.EnvironmentVariables.Remove(v);
            i.EnvironmentVariables["PYTHONIOENCODING"] = "utf-8";
            using (Process p = new Process())
            {
                p.StartInfo = i;
                p.OutputDataReceived += (s, e) => { if (e.Data != null) { Log(e.Data); if (line != null) line(e.Data); } };
                p.ErrorDataReceived += (s, e) => { if (e.Data != null) Log(e.Data); };
                lock (gate) { Stop(); p.Start(); running = p; }
                p.PriorityClass = ProcessPriorityClass.BelowNormal;
                p.BeginOutputReadLine(); p.BeginErrorReadLine();
                p.WaitForExit();
                lock (gate) running = null;
                Stop();
                Log(string.Format("=== {0}: code {1}, {2:0.0} s", what, p.ExitCode, w.Elapsed.TotalSeconds));
                if (p.ExitCode != 0)
                    throw new UserError("Setup failed at this step: " + what + ".\n\nThe details are in " + Paths.SetupLog);
            }
        }
    }
}
