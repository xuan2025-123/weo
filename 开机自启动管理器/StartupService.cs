using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Security.Principal;
using Microsoft.Win32;

namespace StartupManager
{
    // 开机启动项服务: 读写 Run 注册表键与禁用备份键
    public static class StartupService
    {
        public const string RunPath = @"Software\Microsoft\Windows\CurrentVersion\Run";
        public const string BackupPath = @"Software\StartupManager\DisabledBackup";
        public const string SelfValueName = "StartupManager";

        public static bool IsAdmin
        {
            get
            {
                try
                {
                    using (var id = WindowsIdentity.GetCurrent())
                        return new WindowsPrincipal(id).IsInRole(WindowsBuiltInRole.Administrator);
                }
                catch { return false; }
            }
        }

        // 取当前 exe 的完整路径
        public static string ExePath
        {
            get
            {
                return Process.GetCurrentProcess().MainModule.FileName;
            }
        }

        public static string CommandForSelf()
        {
            return "\"" + ExePath + "\"";
        }

        // 用户级启动项: Run 键(启用) + DisabledBackup 键(禁用)
        public static List<StartupEntry> GetUserEntries()
        {
            var list = new List<StartupEntry>();

            using (var run = Registry.CurrentUser.OpenSubKey(RunPath))
            {
                if (run != null)
                {
                    foreach (string name in run.GetValueNames())
                    {
                        object v = run.GetValue(name);
                        if (v == null) continue;
                        string cmd = v.ToString();
                        if (string.IsNullOrWhiteSpace(cmd)) continue;
                        list.Add(new StartupEntry
                        {
                            Name = name,
                            Command = cmd,
                            Enabled = true,
                            IsSystemLevel = false
                        });
                    }
                }
            }

            using (var bak = Registry.CurrentUser.OpenSubKey(BackupPath))
            {
                if (bak != null)
                {
                    foreach (string name in bak.GetValueNames())
                    {
                        object v = bak.GetValue(name);
                        if (v == null) continue;
                        string cmd = v.ToString();
                        if (string.IsNullOrWhiteSpace(cmd)) continue;
                        list.Add(new StartupEntry
                        {
                            Name = name,
                            Command = cmd,
                            Enabled = false,
                            IsSystemLevel = false,
                            IsFromBackup = true
                        });
                    }
                }
            }
            return list;
        }

        // 系统级启动项: HKLM Run(需管理员才能完整读取/写入)
        public static List<StartupEntry> GetSystemEntries()
        {
            var list = new List<StartupEntry>();
            try
            {
                using (var run = Registry.LocalMachine.OpenSubKey(RunPath))
                {
                    if (run != null)
                    {
                        foreach (string name in run.GetValueNames())
                        {
                            object v = run.GetValue(name);
                            if (v == null) continue;
                            string cmd = v.ToString();
                            if (string.IsNullOrWhiteSpace(cmd)) continue;
                            list.Add(new StartupEntry
                            {
                                Name = name,
                                Command = cmd,
                                Enabled = true,
                                IsSystemLevel = true
                            });
                        }
                    }
                }
            }
            catch { }
            return list;
        }

        public static bool AddUserEntry(string name, string command)
        {
            try
            {
                using (var key = Registry.CurrentUser.CreateSubKey(RunPath, true))
                {
                    if (key == null) return false;
                    key.SetValue(name, command, RegistryValueKind.String);
                    return true;
                }
            }
            catch { return false; }
        }

        // 禁用: 从 Run 移到 DisabledBackup
        public static bool DisableUserEntry(string name)
        {
            try
            {
                string cmd = null;
                using (var run = Registry.CurrentUser.OpenSubKey(RunPath))
                {
                    if (run != null)
                    {
                        object v = run.GetValue(name);
                        if (v != null) cmd = v.ToString();
                    }
                }
                if (cmd == null) return false;
                using (var bak = Registry.CurrentUser.CreateSubKey(BackupPath, true))
                {
                    if (bak == null) return false;
                    bak.SetValue(name, cmd, RegistryValueKind.String);
                }
                using (var run = Registry.CurrentUser.OpenSubKey(RunPath, true))
                {
                    if (run != null) run.DeleteValue(name, false);
                }
                return true;
            }
            catch { return false; }
        }

        // 启用: 从 DisabledBackup 移回 Run
        public static bool EnableUserEntry(string name)
        {
            try
            {
                string cmd = null;
                using (var bak = Registry.CurrentUser.OpenSubKey(BackupPath))
                {
                    if (bak != null)
                    {
                        object v = bak.GetValue(name);
                        if (v != null) cmd = v.ToString();
                    }
                }
                // 备份键没有也从 Run 里找
                if (cmd == null)
                {
                    using (var run = Registry.CurrentUser.OpenSubKey(RunPath))
                    {
                        if (run != null)
                        {
                            object v = run.GetValue(name);
                            if (v != null) cmd = v.ToString();
                        }
                    }
                }
                if (cmd == null) return false;
                using (var run = Registry.CurrentUser.CreateSubKey(RunPath, true))
                {
                    if (run == null) return false;
                    run.SetValue(name, cmd, RegistryValueKind.String);
                }
                using (var bak = Registry.CurrentUser.OpenSubKey(BackupPath, true))
                {
                    if (bak != null) bak.DeleteValue(name, false);
                }
                return true;
            }
            catch { return false; }
        }

        public static bool RemoveUserEntry(string name, bool fromBackup)
        {
            try
            {
                using (var key = Registry.CurrentUser.OpenSubKey(fromBackup ? BackupPath : RunPath, true))
                {
                    if (key == null) return false;
                    key.DeleteValue(name, false);
                    return true;
                }
            }
            catch { return false; }
        }

        public static bool RemoveSystemEntry(string name)
        {
            if (!IsAdmin) return false;
            try
            {
                using (var key = Registry.LocalMachine.OpenSubKey(RunPath, true))
                {
                    if (key == null) return false;
                    key.DeleteValue(name, false);
                    return true;
                }
            }
            catch { return false; }
        }

        public static bool IsSelfStartupEnabled()
        {
            try
            {
                using (var run = Registry.CurrentUser.OpenSubKey(RunPath))
                {
                    if (run == null) return false;
                    object v = run.GetValue(SelfValueName);
                    return v != null && !string.IsNullOrWhiteSpace(v.ToString());
                }
            }
            catch { return false; }
        }

        public static bool SetSelfStartup(bool enabled)
        {
            try
            {
                using (var run = Registry.CurrentUser.CreateSubKey(RunPath, true))
                {
                    if (run == null) return false;
                    if (enabled)
                        run.SetValue(SelfValueName, CommandForSelf(), RegistryValueKind.String);
                    else
                        run.DeleteValue(SelfValueName, false);
                    return true;
                }
            }
            catch { return false; }
        }
    }
}
