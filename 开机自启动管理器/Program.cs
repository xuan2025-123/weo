using System;
using System.Globalization;
using System.IO;
using System.Threading;
using System.Windows.Forms;
using Microsoft.Win32;

namespace StartupManager
{
    static class Program
    {
        public const string RepoUrl = "https://github.com/xuanhhx/system-tools-manager";

        [STAThread]
        static void Main(string[] args)
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);

            // --list-langs: 输出语言清单
            if (Array.Exists(args, a => a == "--list-langs"))
            {
                for (int i = 0; i < Loc.Count; i++)
                    Console.WriteLine(Loc.Tags[i] + "\t" + Loc.Names[i]);
                return;
            }

            string tag = null;
            foreach (string a in args)
                if (a.StartsWith("--lang=", StringComparison.OrdinalIgnoreCase))
                    tag = a.Substring(7);

            if (string.IsNullOrEmpty(tag)) tag = LoadLanguage();
            if (string.IsNullOrEmpty(tag)) tag = DetectSystemLanguage();

            int idx = Loc.Resolve(tag);
            if (idx < 0) idx = 0;  // 默认 zh-CN
            Loc.Current = idx;

            Application.Run(new MainForm());
        }

        static string LoadLanguage()
        {
            try
            {
                var dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                    "Xuanhhx", "StartupManager");
                string f = Path.Combine(dir, "lang.txt");
                if (File.Exists(f))
                {
                    string s = File.ReadAllText(f).Trim().Trim('\uFEFF');
                    if (s.Length > 0) return s;
                }
                using (var k = Registry.CurrentUser.OpenSubKey(@"Software\Xuanhhx\StartupManager"))
                {
                    if (k != null)
                    {
                        object v = k.GetValue("Language");
                        if (v != null && v.ToString().Trim().Length > 0) return v.ToString().Trim();
                    }
                }
            }
            catch { }
            return null;
        }

        static string DetectSystemLanguage()
        {
            try
            {
                var ci = CultureInfo.CurrentUICulture;
                if (ci != null && !string.IsNullOrEmpty(ci.Name)) return ci.Name;
            }
            catch { }
            return "zh-CN";
        }
    }
}
