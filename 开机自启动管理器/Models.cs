using System;
using System.IO;

namespace StartupManager
{
    // 已安装应用信息
    public class AppInfo
    {
        public string Name { get; set; }
        public string ExePath { get; set; }
        public string Source { get; set; }  // "开始菜单" / "注册表"
    }

    // 开机启动项
    public class StartupEntry
    {
        public string Name { get; set; }
        public string Command { get; set; }
        public bool Enabled { get; set; }
        public bool IsSystemLevel { get; set; }
        public bool IsFromBackup { get; set; }

        // 从命令中提取 exe 路径(去掉引号与参数)
        public string DisplayPath
        {
            get
            {
                string c = Command ?? "";
                c = c.Trim();
                if (c.StartsWith("\""))
                {
                    int q = c.IndexOf('"', 1);
                    if (q > 0) return c.Substring(1, q - 1);
                }
                int sp = c.IndexOf(' ');
                return sp > 0 ? c.Substring(0, sp) : c;
            }
        }
    }
}
