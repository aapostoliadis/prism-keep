// Prism Keep Setup - one-file installer.
// The game files travel inside this .exe as a zip archive appended after the program itself.
// Setup unpacks them to a temporary folder, runs Install.ps1 from that folder (shortcuts,
// Installed apps entry, uninstaller), then removes the temporary folder.
// The version comes from SetupVersion.Value, which make_setup.py generates from ProjectVersion in
// Config/DefaultGame.ini.
// Built by Tools/make_setup.py with the C# compiler that ships with Windows (.NET Framework 4.x),
// so it runs on any Windows 10/11 PC without installing anything first.
using System;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Text;

static class Setup
{
    const string Magic = "PKSETUP1";   // last 8 bytes of the file; the 8 bytes before hold the archive offset

    static int Main(string[] args)
    {
        Console.Title = "Prism Keep Setup " + SetupVersion.Value;
        Console.WriteLine();
        Console.WriteLine("  Prism Keep " + SetupVersion.Value + " - Setup");
        Console.WriteLine();

        string self = Assembly.GetExecutingAssembly().Location;
        string temp = Path.Combine(Path.GetTempPath(), "PrismKeepSetup-" + Guid.NewGuid().ToString("N").Substring(0, 8));
        int code = 1;
        try
        {
            using (FileStream file = new FileStream(self, FileMode.Open, FileAccess.Read, FileShare.Read))
            {
                long start = FindArchive(file);
                if (start < 0) return Fail("This setup file is damaged or incomplete (no game archive inside). Download or copy it again.", args);
                using (ZipArchive zip = new ZipArchive(new Window(file, start, file.Length - 16 - start), ZipArchiveMode.Read))
                {
                    long total = 0;
                    foreach (ZipArchiveEntry e in zip.Entries) total += e.Length;
                    long free = new DriveInfo(Path.GetPathRoot(Path.GetFullPath(temp))).AvailableFreeSpace;
                    if (free < total * 2 + (200L << 20))
                        return Fail(string.Format("Not enough free disk space: about {0:N1} GB is needed while installing, {1:N1} GB is free.",
                            (total * 2) / 1073741824.0, free / 1073741824.0), args);
                    Console.WriteLine("  Unpacking the game ({0:N0} MB)...", total >> 20);
                    Unpack(zip, temp, total);
                }
            }

            string script = Path.Combine(temp, "Install.ps1");
            string game = Path.Combine(temp, "Windows");
            if (!File.Exists(script) || !File.Exists(Path.Combine(game, "Game.exe")))
                return Fail("The game archive inside this setup file is incomplete.", args);

            StringBuilder cmd = new StringBuilder();
            cmd.AppendFormat("-NoProfile -ExecutionPolicy Bypass -File \"{0}\" -Source \"{1}\"", script, game);
            foreach (string a in args) cmd.Append(' ').Append(Quote(a));
            ProcessStartInfo psi = new ProcessStartInfo("powershell.exe", cmd.ToString());
            psi.UseShellExecute = false;
            using (Process p = Process.Start(psi))
            {
                p.WaitForExit();
                code = p.ExitCode;
            }
        }
        catch (Exception ex)
        {
            code = Fail("Setup stopped: " + ex.Message, args);
        }
        finally
        {
            try { if (Directory.Exists(temp)) Directory.Delete(temp, true); } catch { }
        }
        return code;
    }

    static long FindArchive(FileStream file)
    {
        if (file.Length < 32) return -1;
        byte[] tail = new byte[16];
        file.Seek(-16, SeekOrigin.End);
        if (file.Read(tail, 0, 16) != 16) return -1;
        if (Encoding.ASCII.GetString(tail, 8, 8) != Magic) return -1;
        long start = BitConverter.ToInt64(tail, 0);
        return (start > 0 && start < file.Length - 16) ? start : -1;
    }

    static void Unpack(ZipArchive zip, string dest, long total)
    {
        string root = Path.GetFullPath(dest) + Path.DirectorySeparatorChar;
        byte[] buf = new byte[1 << 20];
        long done = 0;
        int shown = -1;
        foreach (ZipArchiveEntry e in zip.Entries)
        {
            string path = Path.GetFullPath(Path.Combine(root, e.FullName.Replace('/', Path.DirectorySeparatorChar)));
            if (!path.StartsWith(root, StringComparison.OrdinalIgnoreCase)) continue;   // never write outside the folder
            if (e.FullName.EndsWith("/")) { Directory.CreateDirectory(path); continue; }
            Directory.CreateDirectory(Path.GetDirectoryName(path));
            using (Stream src = e.Open())
            using (FileStream dst = new FileStream(path, FileMode.Create, FileAccess.Write))
            {
                int n;
                while ((n = src.Read(buf, 0, buf.Length)) > 0)
                {
                    dst.Write(buf, 0, n);
                    done += n;
                    int pct = total > 0 ? (int)(done * 100 / total) : 100;
                    if (pct != shown) { shown = pct; Console.Write("\r  {0,3}%", pct); }
                }
            }
        }
        if (shown < 100) Console.Write("\r  100%");
        Console.WriteLine();
        Console.WriteLine();
    }

    static string Quote(string a)
    {
        if (a.Length > 0 && a.IndexOfAny(new char[] { ' ', '\t', '"' }) < 0) return a;
        return "\"" + a.Replace("\"", "\\\"") + "\"";
    }

    static int Fail(string msg, string[] args)
    {
        ConsoleColor old = Console.ForegroundColor;
        Console.ForegroundColor = ConsoleColor.Red;
        Console.WriteLine("  " + msg);
        Console.ForegroundColor = old;
        if (Array.IndexOf(args, "-Quiet") < 0)
        {
            Console.Write("Press Enter to close");
            Console.ReadLine();
        }
        return 1;
    }

    // A read-only view of part of the setup file: the zip archive that follows the program.
    sealed class Window : Stream
    {
        readonly Stream inner; readonly long start, length; long pos;
        public Window(Stream s, long start, long length) { inner = s; this.start = start; this.length = length; }
        public override bool CanRead { get { return true; } }
        public override bool CanSeek { get { return true; } }
        public override bool CanWrite { get { return false; } }
        public override long Length { get { return length; } }
        public override long Position { get { return pos; } set { pos = value; } }
        public override void Flush() { }
        public override int Read(byte[] buffer, int offset, int count)
        {
            long left = length - pos;
            if (left <= 0) return 0;
            if (count > left) count = (int)left;
            inner.Seek(start + pos, SeekOrigin.Begin);
            int n = inner.Read(buffer, offset, count);
            pos += n;
            return n;
        }
        public override long Seek(long offset, SeekOrigin origin)
        {
            long p = origin == SeekOrigin.Begin ? offset : origin == SeekOrigin.Current ? pos + offset : length + offset;
            if (p < 0) throw new IOException("seek before start");
            pos = p;
            return pos;
        }
        public override void SetLength(long value) { throw new NotSupportedException(); }
        public override void Write(byte[] buffer, int offset, int count) { throw new NotSupportedException(); }
    }
}
