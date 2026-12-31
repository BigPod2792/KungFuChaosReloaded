// Reads the player's copy: an original Xbox disc image (XDVDFS), or a folder with the
// files of one. Lists the files and copies them out.
using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;
using System.Text;

namespace KfcLauncher
{
    /// <summary>A problem to show to the player as it is.</summary>
    class UserError : Exception
    {
        public UserError(string message) : base(message) { }
    }

    class DiscFile
    {
        public string Path;     // relative, with backslashes
        public string Source;   // the image, or the file itself
        public long Offset;     // in Source
        public long Size;
    }

    class Disc : IDisposable
    {
        const int Sector = 2048;
        static readonly byte[] Magic = Encoding.ASCII.GetBytes("MICROSOFT*XBOX*MEDIA");
        // Where the game partition can start: a bare image, rebuilt images, full dumps.
        static readonly long[] Bases = { 0, 0xFD90, 0x30600, 0x2080000, 0xFD90000, 0x18300000 };

        readonly FileStream f;      // null for a folder
        readonly long start;
        readonly string source;
        public readonly List<DiscFile> Files = new List<DiscFile>();
        public long TotalSize;

        public Disc(string path)
        {
            source = System.IO.Path.GetFullPath(path);
            if (Directory.Exists(source))
            {
                string top = source.TrimEnd('\\') + "\\";
                foreach (string x in Directory.GetFiles(source, "*", SearchOption.AllDirectories))
                    Files.Add(new DiscFile { Path = x.Substring(top.Length), Source = x, Size = new FileInfo(x).Length });
                foreach (DiscFile x in Files) TotalSize += x.Size;
                return;
            }
            f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 16);
            try
            {
                start = -1;
                foreach (long b in Bases)
                {
                    byte[] head = Read(b + 32 * Sector, Magic.Length);
                    if (Same(head, Magic)) { start = b; break; }
                }
                if (start < 0)
                    throw new UserError("This file is not an original Xbox disc image.");
                byte[] d = Read(start + 32 * Sector, 0x1C);
                Walk(BitConverter.ToUInt32(d, 0x14), BitConverter.ToUInt32(d, 0x18), "", 0);
                foreach (DiscFile x in Files) TotalSize += x.Size;
            }
            catch { f.Dispose(); throw; }
        }

        public void Dispose() { if (f != null) f.Dispose(); }

        static bool Same(byte[] a, byte[] b)
        {
            if (a.Length != b.Length) return false;
            for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
            return true;
        }

        byte[] Read(long at, int size)
        {
            byte[] b = new byte[size];
            int n = 0, got;
            f.Position = at;
            while (n < size && (got = f.Read(b, n, size - n)) > 0) n += got;
            if (n < size) Array.Resize(ref b, n);
            return b;
        }

        // A name comes from the image: it must stay one path component.
        static bool Safe(string name)
        {
            return name != "." && name != ".." && name.IndexOfAny(System.IO.Path.GetInvalidFileNameChars()) < 0;
        }

        // Entries form a tree but also lie one after another in each sector.
        void Walk(uint sector, uint size, string dir, int depth)
        {
            if (depth > 16 || size > (64 << 20)) throw new UserError("The disc image is damaged.");
            byte[] d = Read(start + (long)sector * Sector, (int)size);
            for (int page = 0; page < d.Length; page += Sector)
            {
                int end = Math.Min(d.Length, page + Sector), at = page;
                while (at + 14 <= end)
                {
                    int len = d[at + 13];
                    if ((BitConverter.ToUInt32(d, at) == 0xFFFFFFFF) || len == 0 || at + 14 + len > end) break;
                    string name = Encoding.ASCII.GetString(d, at + 14, len);
                    uint s = BitConverter.ToUInt32(d, at + 4), n = BitConverter.ToUInt32(d, at + 8);
                    if (!Safe(name)) throw new UserError("The disc image is damaged.");
                    if ((d[at + 12] & 0x10) != 0) Walk(s, n, dir + name + "\\", depth + 1);
                    else Files.Add(new DiscFile { Path = dir + name, Source = source, Offset = start + (long)s * Sector, Size = n });
                    at += (14 + len + 3) & ~3;
                }
            }
        }

        public DiscFile Find(string name)
        {
            foreach (DiscFile x in Files)
                if (string.Equals(x.Path, name, StringComparison.OrdinalIgnoreCase)) return x;
            return null;
        }

        public string Sha256(DiscFile x)
        {
            byte[] b = new byte[x.Size];
            int n = 0, got;
            using (FileStream i = Open(x))
                while (n < b.Length && (got = i.Read(b, n, b.Length - n)) > 0) n += got;
            using (SHA256 h = SHA256.Create())
                return Hex(h.ComputeHash(b, 0, n));
        }

        static FileStream Open(DiscFile x)
        {
            FileStream i = new FileStream(x.Source, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 16);
            i.Position = x.Offset;
            return i;
        }

        public static string Hex(byte[] b)
        {
            StringBuilder s = new StringBuilder();
            foreach (byte v in b) s.Append(v.ToString("x2"));
            return s.ToString();
        }

        /// <summary>Copies every file; progress gets the share done, 0 to 1.</summary>
        public void Extract(string folder, Action<double> progress, Func<bool> cancelled)
        {
            if (string.Equals(System.IO.Path.GetFullPath(folder).TrimEnd('\\'), source.TrimEnd('\\'), StringComparison.OrdinalIgnoreCase))
                throw new UserError("That is the launcher's own folder. Choose your copy of the disc.");
            byte[] b = new byte[1 << 20];
            long done = 0;
            foreach (DiscFile x in Files)
            {
                string to = System.IO.Path.Combine(folder, x.Path);
                Directory.CreateDirectory(System.IO.Path.GetDirectoryName(to));
                using (FileStream i = Open(x))
                using (FileStream o = new FileStream(to, FileMode.Create, FileAccess.Write))
                {
                    long left = x.Size;
                    while (left > 0)
                    {
                        if (cancelled()) throw new OperationCanceledException();
                        int got = i.Read(b, 0, (int)Math.Min(b.Length, left));
                        if (got <= 0) throw new UserError("Your copy is incomplete: it ends inside " + x.Path + ".");
                        o.Write(b, 0, got);
                        left -= got;
                        done += got;
                        progress((double)done / Math.Max(1, TotalSize));
                    }
                }
            }
        }
    }
}
