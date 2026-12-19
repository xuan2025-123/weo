using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using Microsoft.Win32;

namespace StartupManager
{
    // 已安装应用扫描器
    public static class AppScanner
    {
        // COM 接口: WScript.Shell 用于解析 .lnk 快捷方式
        [ComImport]
        [Guid("72C24DD5-D70A-438B-8A42-98424B88AFB8")]
        private class WScriptShell
        {
            [DispId(3)]
            public extern object CreateShortcut(string path);
        }

        public static Dictionary<string, AppInfo> ScanInstalledApps()
        {
            var apps = new Dictionary<string, AppInfo>(StringComparer.OrdinalIgnoreCase);
            ScanStartMenuApps(apps);
            ScanRegistryApps(apps);
            return apps;
        }

        static IEnumerable<string> EnumerateFiles(string root, string pattern, int depth)
        {
            if (depth < 0 || !Directory.Exists(root)) yield break;
            string[] files;
            try { files = Directory.GetFiles(root, pattern); }
            catch { yield break; }
            foreach (string f in files) yield return f;
            if (depth == 0) yield break;
            string[] dirs;
            try { dirs = Directory.GetDirectories(root); }
            catch { yield break; }
            foreach (string d in dirs)
                foreach (string f in EnumerateFiles(d, pattern, depth - 1))
                    yield return f;
        }

        static void ScanStartMenuApps(Dictionary<string, AppInfo> apps)
        {
            var roots = new List<string>();
            string programData = Environment.GetFolderPath(Environment.SpecialFolder.CommonPrograms);
            string userPrograms = Environment.GetFolderPath(Environment.SpecialFolder.Programs);
            string desktop = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
            string commonDesktop = Environment.GetFolderPath(Environment.SpecialFolder.CommonDesktopDirectory);
            if (!string.IsNullOrEmpty(programData)) roots.Add(programData);
            if (!string.IsNullOrEmpty(userPrograms)) roots.Add(userPrograms);
            if (!string.IsNullOrEmpty(desktop)) roots.Add(desktop);
            if (!string.IsNullOrEmpty(commonDesktop)) roots.Add(commonDesktop);

            foreach (string root in roots)
            {
                foreach (string lnk in EnumerateFiles(root, "*.lnk", 3))
                {
                    try
                    {
                        string target = ResolveShortcutTarget(lnk);
                        if (string.IsNullOrEmpty(target)) continue;
                        if (!File.Exists(target)) continue;
                        if (!target.EndsWith(".exe", StringComparison.OrdinalIgnoreCase)) continue;
                        string name = Path.GetFileNameWithoutExtension(lnk);
                        if (string.IsNullOrWhiteSpace(name)) continue;
                        if (apps.ContainsKey(name)) continue;
                        apps[name] = new AppInfo
                        {
                            Name = name,
                            ExePath = target,
                            Source = Loc.T("src_startmenu")
                        };
                    }
                    catch { }
                }
            }
        }

        static string ResolveShortcutTarget(string lnk)
        {
            object shell = null;
            object sc = null;
            try
            {
                shell = new WScriptShell();
                Type t = shell.GetType();
                sc = t.InvokeMember("CreateShortcut",
                    System.Reflection.BindingFlags.InvokeMethod, null, shell, new object[] { lnk });
                object target = sc.GetType().InvokeMember("TargetPath",
                    System.Reflection.BindingFlags.GetProperty, null, sc, null);
                return target == null ? null : target.ToString();
            }
            catch { return null; }
            finally
            {
                if (sc != null) Marshal.FinalReleaseComObject(sc);
                if (shell != null) Marshal.FinalReleaseComObject(shell);
            }
        }

        static void ScanRegistryApps(Dictionary<string, AppInfo> apps)
        {
            string[] keys =
            {
                @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall",
                @"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall"
            };
            RegistryKey[] roots = { Registry.LocalMachine, Registry.CurrentUser };

            foreach (var root in roots)
            {
                foreach (string path in keys)
                {
                    try
                    {
                        using (var parent = root.OpenSubKey(path))
                        {
                            if (parent == null) continue;
                            foreach (string sub in parent.GetSubKeyNames())
                            {
                                try
                                {
                                    using (var k = parent.OpenSubKey(sub))
                                    {
                                        if (k == null) continue;
                                        object dn = k.GetValue("DisplayName");
                                        if (dn == null || string.IsNullOrWhiteSpace(dn.ToString())) continue;
                                        string name = dn.ToString();
                                        if (apps.ContainsKey(name)) continue;

                                        string exe = ExtractExeFromRegistry(k);
                                        if (string.IsNullOrEmpty(exe)) continue;

                                        apps[name] = new AppInfo
                                        {
                                            Name = name,
                                            ExePath = exe,
                                            Source = Loc.T("src_registry")
                                        };
                                    }
                                }
                                catch { }
                            }
                        }
                    }
                    catch { }
                }
            }
        }

        static string ExtractExeFromRegistry(RegistryKey k)
        {
            // DisplayIcon 常为 "path,index" 或 "path"
            object di = k.GetValue("DisplayIcon");
            if (di != null)
            {
                string s = di.ToString().Trim();
                int comma = s.IndexOf(',');
                if (comma > 0) s = s.Substring(0, comma);
                s = s.Trim('"');
                if (s.EndsWith(".exe", StringComparison.OrdinalIgnoreCase) && File.Exists(s))
                    return s;
            }
            // InstallLocation + 搜索 *.exe
            object il = k.GetValue("InstallLocation");
            if (il != null)
            {
                string dir = il.ToString().Trim().Trim('"');
                if (Directory.Exists(dir))
                {
                    string[] exes;
                    try { exes = Directory.GetFiles(dir, "*.exe", SearchOption.TopDirectoryOnly); }
                    catch { exes = new string[0]; }
                    if (exes.Length > 0) return exes[0];
                }
            }
            return null;
        }
    }
}
