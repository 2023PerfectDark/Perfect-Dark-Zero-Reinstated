using System;
using System.IO;
using System.IO.Compression;
using System.IO.MemoryMappedFiles;
using System.Reflection;
using System.Security.Cryptography;
using System.Web.Script.Serialization;

// Optional local data import only. No process launch, writes into the source, or
// archive-supplied paths. Only files on the embedded v148 allowlist can land.
internal static class ReinstatedExtras {
    private const string SetupHash = "af09a35bf8b96128d49af5fc18f8a6c51f827cb9593fe133278af55e973f4dbf";
    private const int SetupBytes = 786851328, Offset = 2132, PayloadBytes = 786843057;
    private const string Prefix = "Perfect Dark Zero Reinstated v148/";
    public sealed class Item {
        public string source { get; set; }
        public string destination { get; set; }
        public string sha256 { get; set; }
        public long size { get; set; }
    }
    static Item[] Items() {
        using (var r = new StreamReader(Assembly.GetExecutingAssembly().GetManifestResourceStream("extras.json")))
            return new JavaScriptSerializer().Deserialize<Item[]>(r.ReadToEnd());
    }
    static string Plain(string path) {
        string full = Path.GetFullPath(path);
        for (string p = full; p != null; p = Path.GetDirectoryName(p)) {
            try {
                if ((File.GetAttributes(p) & FileAttributes.ReparsePoint) != 0)
                    throw new InvalidDataException("Choose a local folder without links or junctions.");
            } catch (FileNotFoundException) {} catch (DirectoryNotFoundException) {}
        }
        return full;
    }
    static string Hash(Stream s) {
        using (var h = SHA256.Create())
            return BitConverter.ToString(h.ComputeHash(s)).Replace("-", "").ToLowerInvariant();
    }
    static bool Valid(string path, Item item) {
        if (!File.Exists(path) || new FileInfo(path).Length != item.size) return false;
        using (var f = File.OpenRead(path)) return Hash(f) == item.sha256;
    }
    static void Store(string root, Item item, Func<Stream> open) {
        string dest = Plain(Path.Combine(root, item.destination));
        if (File.Exists(dest)) {
            if (Valid(dest, item)) return;
            throw new IOException("An existing file differs. Keep it safe and use a fresh folder. " + item.destination);
        }
        Directory.CreateDirectory(Path.GetDirectoryName(dest));
        string tmp = dest + "." + Guid.NewGuid().ToString("N") + ".partial";
        using (var input = open())
        using (var output = new FileStream(tmp, FileMode.CreateNew, FileAccess.Write))
            input.CopyTo(output);
        if (!Valid(tmp, item)) throw new InvalidDataException("Failed to verify " + item.destination);
        File.Move(tmp, dest);
    }
    static void FromPackage(string root, Stream data) {
        using (var payload = new ZipArchive(data, ZipArchiveMode.Read)) {
            foreach (var item in Items()) {
                var entry = payload.GetEntry(Prefix + item.source);
                if (entry == null || entry.Length != item.size) throw new InvalidDataException("Incomplete v148 package.");
                Store(root, item, entry.Open);
            }
        }
    }
    public static void Import(string path, string root) {
        if (String.IsNullOrWhiteSpace(path)) return;
        string input = Plain(path);
        if (Directory.Exists(input)) {
            if (Path.GetFileName(input.TrimEnd('\\','/')).Equals("assets", StringComparison.OrdinalIgnoreCase))
                input = Path.GetDirectoryName(input.TrimEnd('\\','/'));
            if (!Directory.Exists(Plain(Path.Combine(input, "mod_assets")))) return;
            Console.WriteLine("progress 0.96 Verifying local Reinstated files");
            foreach (var item in Items()) {
                string src = Plain(Path.Combine(input, item.destination));
                if (Valid(src, item)) Store(root, item, delegate { return File.OpenRead(src); });
            }
            return;
        }
        string ext = Path.GetExtension(input).ToLowerInvariant();
        if (ext == ".iso") return;
        const string error = "Choose the original Reinstated v148 ZIP or PDZ Setup.exe, or leave optional assets blank.";
        Console.WriteLine("progress 0.96 Reading v148 mod files without running Setup");
        using (var f = File.OpenRead(input)) {
            if (ext == ".exe" && f.Length == SetupBytes && Hash(f) == SetupHash) {
                using (var mm = MemoryMappedFile.CreateFromFile(f, null, 0, MemoryMappedFileAccess.Read,
                         HandleInheritability.None, true))
                using (var data = mm.CreateViewStream(Offset, PayloadBytes, MemoryMappedFileAccess.Read))
                    FromPackage(root, data);
            } else if (ext == ".zip" && f.Length == 783823492 &&
                       Hash(f) == "b7a80d4b89da49383c2ebd26053fb7a25db0a4083c3fd4356b9ebf0aedbed982") {
                using (var z = new ZipArchive(f, ZipArchiveMode.Read)) {
                    var entry = z.GetEntry("PDZ Setup.exe");
                    if (entry == null || entry.Length != SetupBytes) throw new InvalidDataException(error);
                    using (var buffer = new MemoryStream(SetupBytes)) {
                        using (var stream = entry.Open()) stream.CopyTo(buffer);
                        buffer.Position = 0;
                        if (buffer.Length != SetupBytes || Hash(buffer) != SetupHash) throw new InvalidDataException(error);
                        using (var data = new MemoryStream(buffer.GetBuffer(), Offset, PayloadBytes, false))
                            FromPackage(root, data);
                    }
                }
            } else throw new InvalidDataException(error);
        }
    }
}
