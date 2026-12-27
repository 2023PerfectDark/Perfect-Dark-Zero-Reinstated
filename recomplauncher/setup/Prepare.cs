using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

[assembly: System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.8")]

namespace PdzInstaller {
    public static class Engine {
        public static readonly string Home = AppDomain.CurrentDomain.BaseDirectory;
        public static readonly string Root = Path.Combine(Home, "pdz-prepare");
        static readonly string Assets = Path.Combine(Home, "assets");
        static readonly string Marker = Path.Combine(Home, "pdz-prepared-v1.done");
        static readonly StringComparer CI = StringComparer.OrdinalIgnoreCase;
        static readonly CancellationToken Token = CancellationToken.None;
        class UpdateRow { public string Name,Hash; public long Size; }
        static readonly UpdateRow[] Patches = Json<UpdateRow[]>("tu3.json");
        static readonly UpdateRow Xexp = Patches.Single(f => CI.Equals(f.Name,"default.xexp"));
        static string scratch;
        static string input;
        static int lastPercent = -1;

        public static string Read(string name) {
            using (var reader = new StreamReader(Assembly.GetExecutingAssembly().GetManifestResourceStream(name)))
                return reader.ReadToEnd();
        }
        static T Json<T>(string name) { return new JavaScriptSerializer().Deserialize<T>(Read(name)); }

        public static string Checked(string path) {
            string abs = Path.GetFullPath(path);
            if (abs.StartsWith(@"\\",StringComparison.Ordinal)) throw new IOException("Choose a local drive.");
            for (var p = abs; p != null; p = Path.GetDirectoryName(p)) {
                try {
                    if ((File.GetAttributes(p) & FileAttributes.ReparsePoint) != 0)
                        throw new IOException("Choose a folder without links or junctions: " + p);
                } catch (FileNotFoundException) {} catch (DirectoryNotFoundException) {}
            }
            return abs;
        }
        static string Child(string path, string rel) { return Checked(Safe.Child(path,rel)); }
        static string Folder(string path) { Directory.CreateDirectory(Checked(path)); return Checked(path); }
        static string Fresh(string parent) {
            string path=Child(parent,Guid.NewGuid().ToString("N").Substring(0,14));
            if(Directory.Exists(path)||File.Exists(path))throw new IOException("Retry setup in a fresh temporary folder.");
            return path;
        }
        static string Scratch() {
            if (scratch == null) {
                string parent = Environment.GetEnvironmentVariable("RECOMPLAUNCHER") == "1" ?
                    Path.Combine(Home,".recomplauncher-tmp") : Path.Combine(Root,"temp");
                scratch = Folder(Fresh(parent));
            }
            return scratch;
        }
        static string Temp() { return Fresh(Scratch()); }
        static void Progress(int percent,string title) {
            if (lastPercent == percent) return;
            Console.WriteLine("progress "+(percent/100.0).ToString("0.##",CultureInfo.InvariantCulture)+" "+title);
            lastPercent=percent;
        }
        static bool Match(string path, long size, string hash) {
            return File.Exists(path) && new FileInfo(path).Length == size && (hash == null || Safe.Hash(path) == hash);
        }
        static void Publish(string dst, long size, string hash, Action<string> write) {
            if (File.Exists(Checked(dst))) {
                if (Match(dst,size,hash)) return;
                throw new IOException("The existing file differs. Choose a new portable folder: "+dst);
            }
            string tmp=Temp();
            write(tmp);
            if (!Match(tmp,size,hash)) throw new IOException("Could not verify "+Path.GetFileName(dst));
            Folder(Path.GetDirectoryName(dst));
            File.Move(tmp,Checked(dst));
        }
        static void Bytes(string dst,byte[] bytes) {
            Publish(dst,bytes.Length,Safe.Hash(bytes),p => {
                using (var output=new FileStream(p,FileMode.CreateNew,FileAccess.Write))
                    output.Write(bytes,0,bytes.Length);
            });
        }
        static Entry[] Index(bool rev) { return Json<Entry[]>(rev?"rev1-index.json":"retail-index.json"); }
        static void VerifyUpdate(string root) {
            foreach(var f in Patches)
                if(!Match(Child(root,f.Name),f.Size,f.Hash))
                    throw new InvalidDataException("Select the complete US Title Update 3. Missing or incorrect file: "+f.Name);
        }
        static bool Ready() {
            if (!File.Exists(Checked(Marker))) return false;
            var id=File.ReadAllText(Marker);
            if (id != "rev1" && id != "tu3") throw new IOException("Unrecognized setup marker. Choose a new portable folder.");
            bool rev=id=="rev1";
            if (rev && File.Exists(Child(Assets,"default.xexp"))) throw new IOException("Rev 1 cannot use an external Title Update.");
            foreach(var f in Index(rev)) {
                bool xex=CI.Equals(f.Name,"default.xex");
                if (!Match(Child(Assets,f.Name),xex&&rev?Rev1.OutputSize:f.Size,xex?(rev?Rev1.OutputHash:Disc.RetailHash):null))
                    return false;
            }
            if(!rev) {
                if (!Match(Child(Assets,"default.xexp"),Xexp.Size,Xexp.Hash)) return false;
                foreach(var f in Patches) if(!Match(Child(Home,"update/"+f.Name),f.Size,f.Hash))return false;
            }
            return true;
        }

        static bool PackageMagic(Stream stream) {
            var magic=new byte[4];
            if(stream.Read(magic,0,4)!=4)return false;
            string head=Encoding.ASCII.GetString(magic);
            return head=="LIVE" || head=="PIRS";
        }
        static IEnumerable<string> Packages(string path) {
            if(Directory.Exists(path)) {
                foreach(string file in Safe.Files(path)) {
                    using(var s=File.OpenRead(file)) if(!PackageMagic(s))continue;
                    yield return file;
                }
            } else if (CI.Equals(Path.GetExtension(path),".zip")) {
                using(var zip=ZipFile.OpenRead(path)) {
                    long sum=0;
                    foreach(var e in zip.Entries) {
                        if(e.Length<0xA000||e.Length>1073741824)continue;
                        using(var s=e.Open()) if(!PackageMagic(s))continue;
                        if((sum+=e.Length)>2147483648L)throw new InvalidDataException("Choose a smaller add-on ZIP.");
                        var tmp=Child(Temp(),e.Name);
                        Folder(Path.GetDirectoryName(tmp));
                        using(var source=e.Open())
                        using(var dest=new FileStream(tmp,FileMode.CreateNew))
                            Disc.CopyStream(source,dest,e.Length,n=>{},Token);
                        yield return tmp;
                    }
                }
            } else yield return path;
        }
        static string ExtractPackage(Stfs package) {
            var dest=Folder(Temp());
            if(package.Entries.Count==0 || package.Entries.Sum(e=>e.Size)>2147483648L)
                throw new InvalidDataException("Unexpected package size.");
            package.Extract(dest,n=>{},Token);
            return dest;
        }
        static string Update(string path, string source) {
            if(path=="") {
                var parent=Path.GetDirectoryName(source.TrimEnd('\\'));
                if(Directory.Exists(source) && File.Exists(Child(source,"default.xexp")) && parent!=null)
                    path=Child(parent,"update");
            }
            if(path=="" || (!Directory.Exists(path) && !File.Exists(path)))
                throw new InvalidDataException("The original US release requires your Title Update 3 package or ZIP. Rev 1 includes it.");
            path=Checked(path);
            if(Directory.Exists(path) && File.Exists(Child(path,"default.xexp"))) {
                VerifyUpdate(path);
                return path;
            }
            string result=null;
            foreach(string file in Packages(path)) {
                using(var package=new Stfs(file)) {
                    if(!package.Entries.Any(e=>CI.Equals(e.Name,"default.xexp")))continue;
                    if(result!=null)throw new InvalidDataException("Choose only one TU3 package.");
                    result=ExtractPackage(package);
                    VerifyUpdate(result);
                }
            }
            if(result==null)throw new InvalidDataException("Choose a Perfect Dark Zero Title Update 3 package or ZIP.");
            return result;
        }
        static void Dlc(string path, Dictionary<string,string> files) {
            int count=0;
            foreach(string file in Packages(Checked(path))) {
                using(var package=new Stfs(file)) {
                    if(package.ContentType!=2)throw new InvalidDataException("Choose a Perfect Dark Zero DLC package or ZIP.");
                    string folder=ExtractPackage(package);
                    foreach(var f in package.Entries) {
                        string target=Child(Home,"user/0000000000000000/4D5307D3/00000002/"+package.Name+"/"+f.Name);
                        string src=Child(folder,f.Name);
                        if(files.ContainsKey(target)&&Safe.Hash(files[target])!=Safe.Hash(src))
                            throw new InvalidDataException("Conflicting DLC files. Choose one copy of each map pack.");
                        files[target]=src;
                    }
                    count++;
                }
            }
            if(count==0)throw new InvalidDataException("No Perfect Dark Zero map packs found.");
        }

        static void AddDlc(IEnumerable<KeyValuePair<string,string>> addons,bool rev,Dictionary<string,string> files) {
            foreach(var addon in addons) {
                input=addon.Key;
                if(rev) throw new InvalidDataException("Remove external DLC. US Rev 1 already includes the maps.");
                Dlc(addon.Value,files);
            }
            input=null;
        }
        static void CopyDlc(Dictionary<string,string> files) {
            foreach(var pair in files) {
                string src=pair.Value;
                Publish(pair.Key,new FileInfo(src).Length,Safe.Hash(src),p=>File.Copy(src,p));
            }
        }
        static void Extras(string path) {
            input="extras";
            ReinstatedExtras.Import(Checked(path),Home.TrimEnd('\\'));
            input=null;
        }
        static void Run(string[] args) {
            string game="",update="",extras="";
            var addons=new List<KeyValuePair<string,string>>();
            foreach(string arg in args) {
                if(string.IsNullOrWhiteSpace(arg)) continue;
                int pos=arg.IndexOf('=');
                if(!arg.StartsWith("--")||pos<3)throw new ArgumentException("Use --game=path [--update=path] [--dlc=path] [--extras=path].");
                string key=arg.Substring(2,pos-2), value=arg.Substring(pos+1);
                if(string.IsNullOrWhiteSpace(value))continue;
                if(key=="game")game=value;
                else if(key=="update")update=value;
                else if(key=="extras")extras=value;
                else if(key.StartsWith("dlc") && key.Substring(3).All(char.IsDigit))
                    addons.Add(new KeyValuePair<string,string>(key,value));
                else throw new ArgumentException("Unrecognized setup option: "+key);
            }
            Checked(Home);
            var dlc=new Dictionary<string,string>(CI);
            Progress(0,"Checking game data");
            if(Ready()) {
                bool r=File.ReadAllText(Marker)=="rev1";
                if(r && update!="") { input="update"; throw new InvalidDataException("Remove the external update. US Rev 1 already includes it."); }
                AddDlc(addons,r,dlc);
                CopyDlc(dlc);
                if(extras!="")Extras(extras);
                Progress(100,"Already built");
                return;
            }
            input="game";
            if(game=="" || (!File.Exists(game)&&!Directory.Exists(game)))
                throw new InvalidDataException("Choose your US original or US Rev 1 disc image or extracted game.");
            string source=Checked(game);
            if(Directory.Exists(source)&&File.Exists(Child(source,"assets/default.xex")))source=Child(source,"assets");
            using(var disc=new Disc(source)) {
                var found=disc.Entries.ToDictionary(f=>f.Name,CI);
                if(!found.ContainsKey("default.xex"))
                    throw new InvalidDataException("Select the game folder containing default.xex, or a US Perfect Dark Zero ISO.");
                byte[] executable=disc.Bytes(found["default.xex"]);
                var hash=Safe.Hash(executable);
                bool normalized=hash==Rev1.OutputHash;
                bool rev=normalized||hash==Disc.Rev1Hash;
                if(!rev&&hash!=Disc.RetailHash)
                    throw new InvalidDataException("Choose a supported US original, US Rev 1 or prepared Reinstated copy.");
                if(rev&&found.ContainsKey("default.xexp"))
                    throw new InvalidDataException("Choose a clean Rev 1 copy without a separate default.xexp.");
                var entries=Index(rev);
                foreach(var f in entries) {
                    long size=normalized&&CI.Equals(f.Name,"default.xex")?Rev1.OutputSize:f.Size;
                    if(!found.ContainsKey(f.Name) || found[f.Name].Size!=size)
                        throw new InvalidDataException("Incomplete game data. Missing or incorrect file: "+f.Name);
                }
                input="update";
                if(rev&&update!="")throw new InvalidDataException("Remove the external update. US Rev 1 already includes it.");
                string tu=rev?null:Update(update,source);
                AddDlc(addons,rev,dlc);
                Progress(2,rev?"Preparing US Rev 1":"Checking Title Update 3");
                if(rev&&!normalized) {
                    var raw=Folder(Temp());
                    Bytes(Child(raw,"default.xex"),executable);
                    executable=Rev1.Normalize(raw,Scratch(),Token);
                }
                if (rev && File.Exists(Child(Assets,"default.xexp")))
                    throw new IOException("Select a new portable game folder. Existing files belong to the original US release.");
                string markerId=rev?"rev1":"tu3";
                if(File.Exists(Marker)&&File.ReadAllText(Marker)!=markerId)
                    throw new IOException("Select a new portable folder to change game revision.");
                var files=entries.Where(f=>!CI.Equals(f.Name,"default.xex")).OrderBy(f=>found[f.Name].Offset).ToArray();
                long total=files.Sum(f=>f.Size), done=0, needed=0;
                foreach(var f in files) {
                    string dst=Child(Assets,f.Name);
                    if(!File.Exists(dst))needed+=f.Size;
                    else if(!Match(dst,f.Size,null))throw new IOException("Select a new portable folder. Existing file differs: "+f.Name);
                }
                if(new DriveInfo(Path.GetPathRoot(Home)).AvailableFreeSpace<needed+256L*1024*1024)
                    throw new IOException("Additional space needed for game files. Allow "+Safe.Size(needed+256L*1024*1024)+" free.");
                Bytes(Child(Assets,"default.xex"),executable);
                if(!rev) {
                    foreach(var f in Patches)
                        Publish(Child(Home,"update/"+f.Name),f.Size,f.Hash,p=>File.Copy(Child(tu,f.Name),p));
                    Publish(Child(Assets,"default.xexp"),Xexp.Size,Xexp.Hash,p=>File.Copy(Child(tu,Xexp.Name),p));
                }
                foreach(var f in files) {
                    string target=Child(Assets,f.Name);
                    Publish(target,f.Size,null,p=>disc.Copy(found[f.Name],p,n=>{},Token));
                    done+=f.Size;
                    Progress(3+(int)(done*92/total),"Preparing game files");
                }
                CopyDlc(dlc);
                Progress(96,"Checking Reinstated extras");
                Extras(extras!=""?extras:game);
                Bytes(Marker,Encoding.ASCII.GetBytes(markerId));
                Progress(100,"Game ready");
            }
        }

        public static int Main(string[] args) {
            AppContext.SetSwitch("Switch.System.IO.UseLegacyPathHandling",false);
            AppContext.SetSwitch("Switch.System.IO.BlockLongPaths",false);
            Console.OutputEncoding=new UTF8Encoding(false);
            try { Run(args); return 0; }
            catch(Exception ex) {
                string message=ex.Message.Replace('\r',' ').Replace('\n',' ');
                if(input!=null) Console.WriteLine("wrong-input "+input+" "+message);
                else Console.Error.WriteLine(message);
                return input==null?1:2;
            }
        }
    }
}
