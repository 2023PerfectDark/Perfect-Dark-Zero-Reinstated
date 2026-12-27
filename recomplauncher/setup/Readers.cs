using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

namespace PdzInstaller {
 public sealed class PayloadFile {public string source,destination,group,sha256; public long size;}
 public sealed class PayloadManifest {public string version;public PayloadFile[] files;}
 public sealed class Entry {public string Name;public long Offset,Size;}
 public static class Safe {
  public static string Child(string root,string name) {
   if(String.IsNullOrWhiteSpace(name)||Path.IsPathRooted(name)||name.Contains(":"))throw new InvalidDataException("Unsafe file name: "+name);
   var parts=name.Replace('\\','/').Split('/');
   if(parts.Any(p=>p==".."||p=="."||p.Length==0||p.EndsWith(".")||p.EndsWith(" ")||p.IndexOfAny(Path.GetInvalidFileNameChars())>=0||System.Text.RegularExpressions.Regex.IsMatch(p,@"^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])($|\.)",System.Text.RegularExpressions.RegexOptions.IgnoreCase)))throw new InvalidDataException("Unsafe file name: "+name);
   var full=Path.GetFullPath(Path.Combine(root,name));var prefix=Path.GetFullPath(root).TrimEnd('\\')+"\\";
   if(!full.StartsWith(prefix,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException("File leaves installation folder.");return full;
  }
  public static byte[] Read(Stream stream,long offset,int count) {if(offset<0||count<0||offset>stream.Length-count)throw new InvalidDataException("Truncated source file.");stream.Position=offset;var b=new byte[count];int n=0,k;while(n<count&&(k=stream.Read(b,n,count-n))>0)n+=k;if(n!=count)throw new EndOfStreamException();return b;}
  public static uint BE(byte[] b,int p){return ((uint)b[p]<<24)|((uint)b[p+1]<<16)|((uint)b[p+2]<<8)|b[p+3];}
  public static int LE24(byte[] b,int p){return b[p]|b[p+1]<<8|b[p+2]<<16;}
  public static string Hash(Stream s){using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(s)).Replace("-","").ToLowerInvariant();}
  public static string Hash(string p){using(var s=File.OpenRead(p))return Hash(s);}
  public static string Hash(byte[] b){using(var s=new MemoryStream(b))return Hash(s);}
  public static string Quote(string s){return "\""+s.Replace("\"","")+"\"";}
  public static string Size(long n){return (n/1073741824.0).ToString("0.00")+" GB";}
  public static IEnumerable<string> Files(string path) {
   foreach(var f in Directory.GetFiles(path)){if((File.GetAttributes(f)&FileAttributes.ReparsePoint)!=0)throw new IOException("Linked source files are not supported.");yield return f;}
   foreach(var d in Directory.GetDirectories(path)){if((File.GetAttributes(d)&FileAttributes.ReparsePoint)!=0)throw new IOException("Linked source folders are not supported.");foreach(var f in Files(d))yield return f;}
  }
 }
 public sealed class Disc : IDisposable {
  public const string RetailHash="e50192f437bd1ff70a65fae8b5561aa822ab91052fe35fd500594689e130859e";
  public const string Rev1Hash="878618dcc302e4662596fea699e17248b0b1638637c3c64c05e42f03f9390e17";
  public bool IsRev1 {get;private set;}
  public string ExecutableHash {get{return IsRev1?Rev1Hash:RetailHash;}}
  public readonly string PathName;public readonly bool IsFolder;public readonly List<Entry> Entries=new List<Entry>();
  FileStream stream;long partition;HashSet<long> directories=new HashSet<long>();
  public Disc(string path) {
   PathName=Path.GetFullPath(path);IsFolder=Directory.Exists(path);
   if(IsFolder){foreach(var p in Safe.Files(PathName)){var name=p.Substring(PathName.TrimEnd('\\').Length+1).Replace('\\','/');Safe.Child(PathName,name);Entries.Add(new Entry{Name=name,Size=new FileInfo(p).Length});}return;}
   stream=File.OpenRead(path);byte[] header=null;
   foreach(long start in new long[]{0,0xFD90000,0x2080000}){if(stream.Length<start+0x10800)continue;var h=Safe.Read(stream,start+0x10000,2048);if(Encoding.ASCII.GetString(h,0,20)=="MICROSOFT*XBOX*MEDIA"){partition=start;header=h;break;}}
   if(header==null){Dispose();throw new InvalidDataException("This is not a supported Xbox 360 game ISO.");}
   try {Walk(BitConverter.ToUInt32(header,20),BitConverter.ToUInt32(header,24),"",0);if(Entries.Select(e=>e.Name).Distinct(StringComparer.OrdinalIgnoreCase).Count()!=Entries.Count)throw new InvalidDataException("Duplicate disc paths.");}catch{Dispose();throw;}
  }
  void Walk(uint sector,uint length,string prefix,int depth) {
   if(length==0)return;if(depth>32||length>16*1024*1024||!directories.Add(sector))throw new InvalidDataException("Invalid disc directory.");
   if(length==0)return;var data=Safe.Read(stream,partition+(long)sector*2048,(int)length);var seen=new HashSet<int>();var nodes=new Stack<int>();nodes.Push(0);
   while(nodes.Count>0){int o=nodes.Pop();if(o<0||o+14>data.Length||!seen.Add(o))throw new InvalidDataException("Invalid disc entry.");int left=BitConverter.ToUInt16(data,o)*4,right=BitConverter.ToUInt16(data,o+2)*4,n=data[o+13];
    if(n==0||o+14+n>data.Length)throw new InvalidDataException("Invalid disc file name.");string leaf=Encoding.ASCII.GetString(data,o+14,n);string name=prefix+leaf;Safe.Child(System.IO.Path.GetTempPath(),name);
    uint s=BitConverter.ToUInt32(data,o+4),size=BitConverter.ToUInt32(data,o+8);
    if((data[o+12]&16)!=0)Walk(s,size,name+"/",depth+1);else{long offset=partition+(long)s*2048;if(offset>stream.Length-size)throw new InvalidDataException("Disc file is truncated.");Entries.Add(new Entry{Name=name,Offset=offset,Size=size});}
    if(left!=0)nodes.Push(left);if(right!=0)nodes.Push(right);if(Entries.Count>100000)throw new InvalidDataException("Too many disc files.");
   }
  }
  public byte[] Bytes(Entry e){if(e.Size>Rev1.OutputSize)throw new InvalidDataException("Unexpectedly large metadata file.");return IsFolder?File.ReadAllBytes(Safe.Child(PathName,e.Name)):Safe.Read(stream,e.Offset,(int)e.Size);}
  public void Copy(Entry e,string output,Action<long> progress,CancellationToken token){Directory.CreateDirectory(System.IO.Path.GetDirectoryName(output));using(var dest=new FileStream(output,FileMode.CreateNew,FileAccess.Write)){if(IsFolder){using(var input=File.OpenRead(Safe.Child(PathName,e.Name)))CopyStream(input,dest,e.Size,progress,token);}else{stream.Position=e.Offset;CopyStream(stream,dest,e.Size,progress,token);}}}
  public static void CopyStream(Stream src,Stream dest,long length,Action<long> progress,CancellationToken token){var b=new byte[1024*1024];long remaining=length;while(remaining>0){token.ThrowIfCancellationRequested();int n=src.Read(b,0,(int)Math.Min(remaining,b.Length));if(n==0)throw new EndOfStreamException();dest.Write(b,0,n);remaining-=n;progress(n);}}
  public void Dispose(){if(stream!=null)stream.Dispose();}
 }
 public sealed class Stfs : IDisposable {
  public readonly List<Entry> Entries=new List<Entry>();public string Name,DisplayName;public uint TitleId,ContentType;
  FileStream stream;long start;List<int> starts=new List<int>();
  public Stfs(string path){Name=System.IO.Path.GetFileName(path);stream=File.OpenRead(path);try{
   var h=Safe.Read(stream,0,0xA000);string magic=Encoding.ASCII.GetString(h,0,4);if((magic!="LIVE"&&magic!="PIRS")||(h[0x37b]&1)==0)throw new InvalidDataException("Unsupported add-on package.");
   TitleId=Safe.BE(h,0x360);ContentType=Safe.BE(h,0x344);if(TitleId!=0x4D5307D3)throw new InvalidDataException("This add-on belongs to a different game.");
   DisplayName=Encoding.BigEndianUnicode.GetString(h,0x411,256).Split('\0')[0];start=((long)Safe.BE(h,0x340)+4095)&~4095L;
   int table=Safe.LE24(h,0x37e),tables=h[0x37c]|h[0x37d]<<8;var paths=new List<string>();var seen=new HashSet<int>();
   if(tables>4096)throw new InvalidDataException("Invalid package table.");
   for(int t=0;t<tables;t++){if(!seen.Add(table))throw new InvalidDataException("Cyclic package table.");int next;var raw=Block(table,out next);table=next;
    for(int o=0;o<4096;o+=64){if(raw[o]==0)break;int len=raw[o+40]&63;if(len>40||len==0)throw new InvalidDataException("Invalid package name.");string leaf=Encoding.UTF8.GetString(raw,o,len);int parent=raw[o+50]<<8|raw[o+51];if(parent!=65535&&parent>=paths.Count)throw new InvalidDataException("Invalid package parent.");string rel=(parent==65535?"":paths[parent]+"/")+leaf;Safe.Child(System.IO.Path.GetTempPath(),rel);paths.Add(rel);
     if((raw[o+40]&128)!=0)continue;Entries.Add(new Entry{Name=rel,Size=Safe.BE(raw,o+52)});starts.Add(Safe.LE24(raw,o+47));
    }
   }
   if(Entries.Select(e=>e.Name).Distinct(StringComparer.OrdinalIgnoreCase).Count()!=Entries.Count)throw new InvalidDataException("Duplicate package files.");
  }catch{Dispose();throw;}}
  byte[] Block(int i,out int next){if(i<0||i>=0xFFFFFF)throw new InvalidDataException("Invalid package block.");long physical=i,level=170;for(int n=0;n<3;n++){physical+=(i+level)/level;if(i<level)break;level*=170;}
   byte[] raw=Safe.Read(stream,start+physical*4096,4096);long hb=i<170?0:(i/170)*171+i/28900+1+(i>=28900?1:0);var hash=Safe.Read(stream,start+hb*4096+(i%170)*24,24);
   using(var sha=SHA1.Create())if(!sha.ComputeHash(raw).SequenceEqual(hash.Take(20)))throw new InvalidDataException("Damaged add-on: block "+i+" failed verification. Select a clean copy.");next=(int)(Safe.BE(hash,20)&0xffffff);return raw;}
  public void Extract(string folder,Action<long> progress,CancellationToken token){for(int n=0;n<Entries.Count;n++){var e=Entries[n];string p=Safe.Child(folder,e.Name);Directory.CreateDirectory(System.IO.Path.GetDirectoryName(p));using(var output=new FileStream(p,FileMode.CreateNew)){long remaining=e.Size;int i=starts[n];var seen=new HashSet<int>();while(remaining>0){token.ThrowIfCancellationRequested();if(!seen.Add(i))throw new InvalidDataException("Cyclic package file.");int next;var b=Block(i,out next);int count=(int)Math.Min(4096,remaining);output.Write(b,0,count);progress(count);remaining-=count;i=next;}}}}
  public byte[] Bytes(Entry e){if(e.Size>16*1024*1024)throw new InvalidDataException("Metadata too large.");using(var output=new MemoryStream()){long remaining=e.Size;int i=starts[Entries.IndexOf(e)];var seen=new HashSet<int>();while(remaining>0){if(!seen.Add(i))throw new InvalidDataException("Cyclic package file.");int next;var b=Block(i,out next);int count=(int)Math.Min(4096,remaining);output.Write(b,0,count);remaining-=count;i=next;}return output.ToArray();}}
  public void Verify(){for(int n=0;n<Entries.Count;n++){long remaining=Entries[n].Size;int i=starts[n];var seen=new HashSet<int>();while(remaining>0){if(!seen.Add(i))throw new InvalidDataException("Cyclic package file.");int next;Block(i,out next);remaining-=Math.Min(4096,remaining);i=next;}}}
  public void Dispose(){if(stream!=null)stream.Dispose();}
 }

}