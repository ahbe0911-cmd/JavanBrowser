// .NET Framework 4.8, compiled separately from the browser and renderer processes.
using System;
using System.IO;
using System.Net;
using System.Diagnostics;
using System.Globalization;
using System.Text.RegularExpressions;
using System.Threading;
using System.Security.Cryptography;
using System.Web.Script.Serialization;
using System.Windows.Forms;
using Microsoft.Win32;

internal static class JavanUpdate {
    const string Repo = "ahbe0911-cmd/JavanBrowser";
    const string RepositoryId = "1499100970";
    const string Api = "https://api.github.com/repositories/" + RepositoryId + "/releases/latest";
    const string AppKey = @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{8F4C2A91-6B3E-4D72-9A15-3E7C90F4B218}_is1";
    const string Caption = "Javan Browser  |  به‌روزرسانی مرورگر و موتور";
    const string VersionText = "1.4.0";
    static readonly Version Installed = new Version(VersionText);
    static readonly string Root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                                                "JavanBrowser","Updates");
    const int MaxBytes = 512*1024*1024;
    public class Release {
        public string tag_name { get; set; }
        public bool? immutable { get; set; }
        public bool? prerelease { get; set; }
        public bool? draft { get; set; }
        public Asset[] assets { get; set; }
    }
    public class Asset {
        public string name { get; set; }
        public string digest { get; set; }
        public string browser_download_url { get; set; }
        public long size { get; set; }
    }

    static bool IsInstalled() {
        using (var hklm = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry64))
        using (var key = hklm.OpenSubKey(AppKey)) {
            string target = key == null ? null : key.GetValue("InstallLocation") as string;
            return !String.IsNullOrEmpty(target) && String.Equals(
                Path.GetFullPath(target).TrimEnd('\\'), AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\'),
                StringComparison.OrdinalIgnoreCase);
        }
    }

    static bool Trusted(Release release, Asset item) {
        if (release == null || release.draft != false || release.prerelease != false ||
            release.immutable != true || item == null || item.size < 1 || item.size > MaxBytes ||
            !Regex.IsMatch(release.tag_name ?? "", @"\Av[0-9]{1,5}\.[0-9]{1,5}\.[0-9]{1,5}\z") ||
            new Version(release.tag_name.Substring(1)) <= Installed) return false;
        string expected = "JavanBrowser-Setup-" + release.tag_name + ".exe";
        return item.name == expected &&
            item.browser_download_url == "https://github.com/" + Repo + "/releases/download/" + release.tag_name + "/" + expected &&
            Regex.IsMatch(item.digest ?? "", @"\Asha256:[a-f0-9]{64}\z");
    }

    static void Get(Uri url, Stream target, long limit, bool asset) {
        for (int hop = 0; hop < 4; ++hop) {
            if (url.Scheme != "https" || url.Port != 443 || url.UserInfo.Length != 0 ||
                (asset ? (url.Host != "github.com" && url.Host != "release-assets.githubusercontent.com" &&
                          url.Host != "objects.githubusercontent.com") : url.Host != "api.github.com"))
                throw new InvalidDataException();
            var req = (HttpWebRequest)WebRequest.Create(url);
            req.AllowAutoRedirect = false;
            req.Timeout = req.ReadWriteTimeout = 30000;
            req.UserAgent = "JavanBrowser/" + VersionText;
            using (var response = (HttpWebResponse)req.GetResponse()) {
                if ((int)response.StatusCode >= 300 && (int)response.StatusCode < 400) {
                    url = new Uri(url,response.Headers["Location"]);
                    continue;
                }
                if (response.StatusCode != HttpStatusCode.OK || response.ContentLength > limit)
                    throw new InvalidDataException();
                using (var input = response.GetResponseStream()) {
                    byte[] buf = new byte[65536];
                    int n;
                    while ((n = input.Read(buf,0,buf.Length)) > 0) {
                        if (target.Length + n > limit) throw new InvalidDataException();
                        target.Write(buf,0,n);
                    }
                }
                return;
            }
        }
        throw new InvalidDataException();
    }

    static bool Verify(Stream file, Asset item) {
        file.Position = 0;
        using (var sha = SHA256.Create()) {
            return file.Length == item.size &&
                "sha256:" + BitConverter.ToString(sha.ComputeHash(file)).Replace("-","").ToLowerInvariant() == item.digest;
        }
    }

    static void Show(string msg) {
        MessageBox.Show(msg,Caption,MessageBoxButtons.OK,MessageBoxIcon.Information,
            MessageBoxDefaultButton.Button1,MessageBoxOptions.RtlReading | MessageBoxOptions.RightAlign);
    }

    static int Check(Process browser, bool manual) {
        Directory.CreateDirectory(Root);
        var stamp = Path.Combine(Root,"last-check");
        if (!manual && File.Exists(stamp) && DateTime.UtcNow - File.GetLastWriteTimeUtc(stamp) < TimeSpan.FromHours(12))
            return 0;
        if (!manual && browser.WaitForExit(7000)) return 0;
        ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
        Release release;
        using (var data = new MemoryStream()) {
            Get(new Uri(Api), data,1024 * 1024,false);
            release = new JavaScriptSerializer().Deserialize<Release>(System.Text.Encoding.UTF8.GetString(data.ToArray()));
        }
        if (release == null || release.assets == null) throw new InvalidDataException();
        var item = Array.Find(release.assets, x => Trusted(release,x));
        if (item == null) {
            File.WriteAllText(stamp,VersionText);
            if (manual) Show("نسخه فعلی " + VersionText + "\nنسخه پایدار جدیدی با مشخصات لازم برای نصب خودکار پیدا نشد.");
            return 0;
        }
        if (!IsInstalled()) {
            Show("نسخهٔ جدید " + release.tag_name + " آماده است. نسخه قابل حمل خودکار جایگزین نمی‌شود.\n" +
                 "github.com/" + Repo + "/releases/latest");
            File.WriteAllText(stamp,VersionText);
            return 0;
        }
        if (manual) Show("نسخه جدید در پس‌زمینه دریافت می‌شود. نصب پس از بستن مرورگر انجام خواهد شد.");
        var temp = Path.Combine(Root,Guid.NewGuid().ToString("N")+".exe");
        try {
            using (var file = new FileStream(temp,FileMode.CreateNew,FileAccess.ReadWrite,FileShare.None)) {
                Get(new Uri(item.browser_download_url),file,item.size,true);
                if (!Verify(file,item)) throw new InvalidDataException();
            }
            if (!browser.HasExited) {
                Show("نسخهٔ " + release.tag_name + " دریافت شد. پس از خروج از مرورگر نصب شروع می‌شود. " +
                     "اگر ویندوز اجازه خواست، مشخصات نصب‌کننده را بررسی کنید.");
                browser.WaitForExit();
            }
            if (!IsInstalled()) return 0;
            using (var file = new FileStream(temp,FileMode.Open,FileAccess.Read,FileShare.Read)) {
                if (!Verify(file,item)) throw new InvalidDataException();
                var version = FileVersionInfo.GetVersionInfo(temp);
                var numericVersion = new Version(version.FileMajorPart,version.FileMinorPart,version.FileBuildPart);
                if (numericVersion != new Version(release.tag_name.Substring(1)) || version.FilePrivatePart != 0)
                    throw new InvalidDataException();
                // Do not request elevated privileges here. The installer uses normal Windows UAC.
                var info = new ProcessStartInfo(temp,"/SILENT /NORESTART /NOCLOSEAPPLICATIONS");
                info.UseShellExecute = true;
                info.WorkingDirectory = Root;
                using (var setup = Process.Start(info)) {
                    setup.WaitForExit();
                    if (setup.ExitCode != 0) throw new InvalidDataException();
                }
            }
            File.WriteAllText(stamp,release.tag_name);
        } finally {
            if (File.Exists(temp)) File.Delete(temp);
        }
        return 0;
    }

    static int SelfTest() {
        var r = new Release {tag_name="v2.0.0",draft=false,prerelease=false,immutable=true};
        var a = new Asset {name="JavanBrowser-Setup-v2.0.0.exe",size=3,
            browser_download_url="https://github.com/"+Repo+"/releases/download/v2.0.0/JavanBrowser-Setup-v2.0.0.exe",
            digest="sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"};
        if (!Trusted(r,a) || !Verify(new MemoryStream(new byte[]{97,98,99}),a) ||
            Verify(new MemoryStream(new byte[]{97,98,100}),a)) return 1;
        r.immutable = false;
        if (Trusted(r,a)) return 2;
        r.immutable = true;
        a.browser_download_url += ".fake";
        if (Trusted(r,a)) return 3;
        a.browser_download_url = a.browser_download_url.Replace("2.0.0","1.2.0").Replace(".fake","");
        a.name = a.name.Replace("2.0.0","1.2.0");
        r.tag_name = "v1.2.0";
        return Trusted(r,a) ? 4 : 0;
    }

    [STAThread]
    static int Main(string[] args) {
        if (args.Length == 1 && args[0]=="--self-test") return SelfTest();
        if (args.Length != 3 || (args[0] != "auto" && args[0] != "check")) return 1;
        bool manual = args[0]=="check";
        try {
            bool first;
            using (var guard = new Mutex(true,@"Local\JavanStableCheck",out first)) {
                if (!first) {
                    if (manual) Show("بررسی یا دریافت نسخه جدید در جریان است.");
                    return 0;
                }
                using (var browser = Process.GetProcessById(Int32.Parse(args[2],CultureInfo.InvariantCulture))) {
                    var path = Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"JavanBrowser.exe");
                    if (!String.Equals(browser.MainModule.FileName,path,StringComparison.OrdinalIgnoreCase)) return 1;
                    return Check(browser,manual);
                }
            }
        } catch (Exception ex) {
            try {
                File.WriteAllText(Path.Combine(Root,"status.txt"),DateTime.UtcNow.ToString("s") + " " + ex.GetType().Name);
            } catch (IOException) {} catch (UnauthorizedAccessException) {}
            if (manual) Show("بررسی یا دریافت به‌روزرسانی انجام نشد. اتصال به گیت‌هاب و دسترسی نصب را بررسی کنید.");
            return 1;
        }
    }
}
