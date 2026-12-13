// 极简文件夹对比与同步工具 - 合并单文件源码
// 编译：csc /target:winexe /out:文件夹对比同步工具.exe 本文件 /r:System.dll ...
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace FolderSyncTool
{
    // ===== Program.cs =====
    internal static class Program
    {
        [STAThread]
        static void Main()
        {
            // 关键点③长路径支持：关闭 .NET Framework 4.8 的旧式路径处理（260 字符限制）
            // 业务层另对实际 I/O 路径加 \\?\ 前缀，双保险
            AppContext.SetSwitch("Switch.System.IO.UseLegacyPathHandling", false);
            AppContext.SetSwitch("Switch.System.IO.BlockLongPaths", false);

            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }
    }

    // ===== Models.cs =====
    /// <summary>一个文件的索引条目。Key 为相对路径，Value 保存绝对路径与大小。</summary>
    internal sealed class FileEntry
    {
        public string RelativePath { get; set; }
        public string FullPath { get; set; }
        public long Length { get; set; }
        // 该条目来自哪个根目录（多源/多目标合并字典时定位用）
        public string Root { get; set; }
    }

    /// <summary>后台线程向 UI 回报的进度信息。</summary>
    internal sealed class ProgressInfo
    {
        public string Phase { get; set; }   // 阶段描述，例如"正在扫描..."
        public int Done { get; set; }       // 已完成数
        public int Total { get; set; }      // 总数，0 表示不确定
    }

    /// <summary>一次对比会话的上下文，供「执行同步」使用。</summary>
    internal sealed class SessionContext
    {
        public List<DiffItem> Items { get; set; }
        public List<string> SourceRoots { get; set; }
        public List<string> TargetRoots { get; set; }
    }

    // ===== SyncEngine.cs =====
    /// <summary>
    /// 业务核心：目录扫描索引、差异对比、同步执行。
    /// 三大关键点：① 手动栈遍历 + 每层 try-catch 防权限崩溃
    ///             ② 长路径 \\?\ 前缀（配合 app.config 开关）
    ///             ③ 后台线程由 UI 层 Task.Run 驱动，这里通过 IProgress 回报进度
    /// </summary>
    internal static class SyncEngine
    {
        // Windows 文件系统不区分大小写，用 OrdinalIgnoreCase 避免 "Photo" / "photo" 被判成两个文件
        private static readonly StringComparer PathComparer = StringComparer.OrdinalIgnoreCase;

        /// <summary>把用户输入的根目录规范化为：绝对路径 + 末尾反斜杠（不带长路径前缀）</summary>
        public static string NormalizeRoot(string path)
        {
            if (string.IsNullOrWhiteSpace(path))
                throw new ArgumentException("目录不能为空");

            string p = Path.GetFullPath(path.Trim());
            if (!p.EndsWith("\\", StringComparison.Ordinal))
                p += "\\";

            // 盘符根 "D:\" 合法；普通目录末尾加 \ 便于做 Substring
            return p;
        }

        /// <summary>长路径支持：给绝对路径加 \\?\ 前缀（.NET Framework 下必须）</summary>
        public static string ToLongPath(string path)
        {
            if (string.IsNullOrEmpty(path)) return path;
            if (path.StartsWith(@"\\?\", StringComparison.Ordinal)) return path;

            // UNC 路径：\\server\share -> \\?\UNC\server\share
            if (path.StartsWith(@"\\", StringComparison.Ordinal))
                return @"\\?\UNC\" + path.Substring(2);

            // 本地路径：C:\xxx -> \\?\C:\xxx
            return @"\\?\" + path;
        }

        /// <summary>
        /// 扫描多个根目录，合并成一个以「相对路径」为 Key 的字典。
        /// 关键点①：不用 Directory.GetFiles(..., AllDirectories)（遇到无权限目录会整体抛异常），
        ///          改用显式 Stack 逐层遍历，每层访问都包 try-catch，出错就跳过继续。
        /// </summary>
        public static Dictionary<string, FileEntry> ScanRoots(
            List<string> roots, IProgress<ProgressInfo> progress)
        {
            var index = new Dictionary<string, FileEntry>(PathComparer);
            int found = 0;

            foreach (string rootOriginal in roots)
            {
                string root = NormalizeRoot(rootOriginal);

                // \\?\ 前缀路径不能带尾随反斜杠（卷根 X:\ 除外），否则 GetDirectories 抛"路径非法"。
                // 故遍历用 rootIO（无尾随 \），相对路径截取用 rootPrefix（带尾随 \）。
                string rootPrefix = ToLongPath(root);           // 例如 \\?\C:\tmp\fstest\src\
                string rootIO = rootPrefix;
                bool isVolumeRoot = rootIO.Length == 6 && rootIO[5] == '\\'; // \\?\C:\
                if (!isVolumeRoot && rootIO.EndsWith("\\", StringComparison.Ordinal))
                    rootIO = rootIO.TrimEnd('\\');               // \\?\C:\tmp\fstest\src

                var stack = new Stack<string>();
                stack.Push(rootIO);

                while (stack.Count > 0)
                {
                    string currentDir = stack.Pop();
                    string[] subDirs = null;
                    string[] files = null;

                    // 每层访问单独 try-catch：无权限/被删除/路径过长 → 跳过整个目录
                    try
                    {
                        subDirs = Directory.GetDirectories(currentDir);
                        files = Directory.GetFiles(currentDir);
                    }
                    catch (UnauthorizedAccessException) { continue; }
                    catch (DirectoryNotFoundException) { continue; }
                    catch (IOException) { continue; }               // 含 PathTooLongException
                    catch (NotSupportedException) { continue; }
                    catch (System.Security.SecurityException) { continue; }

                    if (files != null)
                    {
                        foreach (string file in files)
                        {
                            // 相对路径 = 绝对路径去掉根前缀（rootPrefix 带尾随 \，截取后无前导 \）
                            string rel = file.Substring(rootPrefix.Length);
                            if (!index.ContainsKey(rel))
                            {
                                long size = 0;
                                try { size = new FileInfo(file).Length; }
                                catch { /* 单文件大小读取失败不影响索引 */ }

                                index[rel] = new FileEntry
                                {
                                    RelativePath = rel,
                                    FullPath = file,     // 存长路径形式，供复制/删除直接用
                                    Length = size,
                                    Root = rootIO
                                };
                            }
                            found++;
                        }
                    }

                    if (subDirs != null)
                    {
                        foreach (string sub in subDirs)
                            stack.Push(sub);   // 深度优先，栈不会因深层目录而产生递归溢出
                    }

                    if (progress != null && found % 50 == 0)
                        progress.Report(new ProgressInfo { Done = found, Total = 0 });
                }

                if (progress != null)
                    progress.Report(new ProgressInfo { Done = found, Total = 0 });
            }

            return index;
        }

        /// <summary>
        /// 差异对比：按相对路径把两个字典做差集/交集。
        /// 源独有（多的文件）/ 目标独有（少的文件）/ 一致（两边都有）。
        /// 默认操作全部为「跳过」——契合「少的不添加、多的不删除」的保守原则，由用户逐行决定。
        /// </summary>
        public static List<DiffItem> Compare(
            Dictionary<string, FileEntry> source,
            Dictionary<string, FileEntry> target)
        {
            var result = new List<DiffItem>();

            foreach (var kv in source)
            {
                FileEntry t;
                bool exists = target.TryGetValue(kv.Key, out t);
                result.Add(new DiffItem
                {
                    RelativePath = kv.Key,
                    Status = exists ? DiffStatus.一致 : DiffStatus.源独有,
                    Action = SyncAction.跳过,
                    Source = kv.Value,
                    Target = exists ? t : null,
                    Size = kv.Value.Length
                });
            }

            foreach (var kv in target)
            {
                if (!source.ContainsKey(kv.Key))
                {
                    result.Add(new DiffItem
                    {
                        RelativePath = kv.Key,
                        Status = DiffStatus.目标独有,
                        Action = SyncAction.跳过,
                        Source = null,
                        Target = kv.Value,
                        Size = kv.Value.Length
                    });
                }
            }

            // RelativePath、Status 排序，展示更稳定；路径列用 OrdinalIgnoreCase
            result.Sort((a, b) =>
            {
                int c = string.Compare(a.RelativePath, b.RelativePath, StringComparison.OrdinalIgnoreCase);
                return c;
            });

            return result;
        }

        /// <summary>
        /// 执行同步：按每行用户选择的操作做 I/O。
        /// 复制：源独有文件 → 目标第一个根目录，复制前 CreateDirectory 父目录。
        /// 删除：目标独有文件 → 删除目标字典里记录的实际路径。
        /// 跳过：不动。「一致」行强制忽略，避免误操作。
        /// 返回成功/失败计数，单项失败不中断整体。
        /// </summary>
        public static SyncResult Execute(
            List<DiffItem> items,
            List<string> targetRoots,
            IProgress<ProgressInfo> progress)
        {
            var result = new SyncResult();

            // 复制统一落到「第一个目标根目录」
            string copyRoot = targetRoots.Count > 0 ? ToLongPath(NormalizeRoot(targetRoots[0])) : null;

            int total = items.Count;
            int i = 0;

            foreach (var item in items)
            {
                i++;
                try
                {
                    // 一致的行无论选什么，都强制跳过（保护两边都有的文件）
                    if (item.Status == DiffStatus.一致 || item.Action == SyncAction.跳过)
                    {
                        result.Skipped++;
                    }
                    else if (item.Action == SyncAction.复制 && item.Status == DiffStatus.源独有)
                    {
                        if (copyRoot == null || item.Source == null)
                        {
                            result.Failed++;
                            continue;
                        }

                        string dest = Path.Combine(copyRoot, item.RelativePath);
                        string parent = Path.GetDirectoryName(dest);
                        if (!string.IsNullOrEmpty(parent) && !Directory.Exists(parent))
                            Directory.CreateDirectory(parent);   // 确保父文件夹结构存在

                        File.Copy(item.Source.FullPath, dest, false);
                        result.Copied++;
                    }
                    else if (item.Action == SyncAction.删除 && item.Status == DiffStatus.目标独有)
                    {
                        if (item.Target == null)
                        {
                            result.Failed++;
                            continue;
                        }
                        File.Delete(item.Target.FullPath);
                        result.Deleted++;
                    }
                    else
                    {
                        // 状态与操作不匹配（例如给「目标独有」选了「复制」）→ 忽略
                        result.Skipped++;
                    }
                }
                catch (Exception ex)
                {
                    result.Failed++;
                    result.Messages.Add(item.RelativePath + "：" + ex.Message);
                }

                if (progress != null)
                    progress.Report(new ProgressInfo { Done = i, Total = total });
            }

            return result;
        }

        /// <summary>
        /// 一键策略：按预设模式批量设置每一行的操作，然后由 UI 调用 Execute 执行。
        /// 镜像同步 = 源独有复制 + 目标独有删除；只增不删 = 只复制源独有；仅删多余 = 只删目标独有。
        /// </summary>
        public static void ApplyQuickMode(List<DiffItem> items, QuickMode mode)
        {
            foreach (var it in items)
            {
                if (it.Status == DiffStatus.一致)
                {
                    it.Action = SyncAction.跳过;   // 两边都有的始终不动
                    continue;
                }
                switch (mode)
                {
                    case QuickMode.镜像同步:
                        it.Action = it.Status == DiffStatus.源独有 ? SyncAction.复制 : SyncAction.删除;
                        break;
                    case QuickMode.只增不删:
                        it.Action = it.Status == DiffStatus.源独有 ? SyncAction.复制 : SyncAction.跳过;
                        break;
                    case QuickMode.仅删多余:
                        it.Action = it.Status == DiffStatus.目标独有 ? SyncAction.删除 : SyncAction.跳过;
                        break;
                }
            }
        }
    }

    internal enum QuickMode { 镜像同步, 只增不删, 仅删多余 }

    internal enum DiffStatus { 源独有, 目标独有, 一致 }

    internal enum SyncAction { 复制, 跳过, 删除 }

    internal sealed class DiffItem
    {
        public string RelativePath { get; set; }
        public DiffStatus Status { get; set; }
        public SyncAction Action { get; set; }
        public FileEntry Source { get; set; }
        public FileEntry Target { get; set; }
        public long Size { get; set; }
    }

    internal sealed class SyncResult
    {
        public int Copied;
        public int Deleted;
        public int Skipped;
        public int Failed;
        public List<string> Messages = new List<string>();
    }

    // ===== MainForm.cs =====
    /// <summary>
    /// 极简文件夹对比与同步工具 - 主界面。
    /// 布局：顶部开始对比；左源/右目标两个列表；中下 DataGridView 差异表；底部执行同步+进度条+状态。
    /// 关键点②：扫描/同步放到 Task.Run 后台线程，进度用 IProgress&lt;ProgressInfo&gt; 回到 UI 线程更新。
    /// </summary>
    internal class MainForm : Form
    {
        private ListBox lstSource;
        private ListBox lstTarget;
        private DataGridView dgv;
        private Button btnCompare;
        private Button btnSync;
        private Button btnAddSrc, btnClearSrc, btnAddTgt, btnClearTgt;
        private ComboBox cmbSyncTarget;      // 一键同步时选择目标文件夹
        private Button btnMirror, btnAddOnly, btnDeleteOnly;  // 三个快捷策略按钮
        private ProgressBar progress;
        private Label lblStatus;

        private SessionContext session;

        public MainForm()
        {
            Text = "极简文件夹对比与同步工具";
            StartPosition = FormStartPosition.CenterScreen;
            MinimumSize = new Size(1060, 700);
            Size = new Size(1200, 780);
            Font = new Font("Microsoft YaHei", 9F);
            BackColor = Color.FromArgb(245, 246, 248);

            // 窗口标题栏图标：从程序集内嵌资源加载（100% 是设计稿，不依赖系统图标缓存）。
            // 注意 /win32icon 只决定资源管理器里的文件图标，不会自动成为窗体 Icon；
            // 而 ExtractAssociatedIcon 会命中系统图标缓存，可能取到旧图标，故改用嵌入资源。
            try
            {
                var stream = typeof(MainForm).Assembly.GetManifestResourceStream("FolderSyncTool.appicon.ico");
                if (stream != null)
                {
                    using (stream)
                    {
                        Icon = new System.Drawing.Icon(stream);
                    }
                }
            }
            catch
            {
                // 加载失败时保留系统默认图标，不影响程序运行
            }

            BuildUI();
        }

        private void BuildUI()
        {
            // ===== 顶部控制区 =====
            var topPanel = new Panel { Dock = DockStyle.Top, Height = 56, Padding = new Padding(16, 10, 16, 0) };
            btnCompare = new Button
            {
                Text = "开始对比",
                Size = new Size(120, 36),
                BackColor = Color.FromArgb(33, 110, 210),
                ForeColor = Color.White,
                FlatStyle = FlatStyle.Flat,
                Font = new Font("Microsoft YaHei", 10F, FontStyle.Bold)
            };
            btnCompare.FlatAppearance.BorderSize = 0;
            btnCompare.Click += BtnCompare_Click;
            var hint = new Label
            {
                Text = "对比后，在「执行操作」列逐行选择：源独有→复制 / 目标独有→删除 / 其余→跳过",
                AutoSize = true,
                ForeColor = Color.FromArgb(110, 118, 128),
                Location = new Point(150, 14)
            };
            topPanel.Controls.Add(hint);
            topPanel.Controls.Add(btnCompare);

            // ===== 中部：源/目标列表区 =====
            var midPanel = new TableLayoutPanel
            {
                Dock = DockStyle.Top,
                Height = 220,
                ColumnCount = 2,
                RowCount = 1,
                Padding = new Padding(16, 6, 16, 6)
            };
            midPanel.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));
            midPanel.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 50));

            var srcGroup = BuildListGroup("源目录（多的文件从这里来）", out lstSource,
                out btnAddSrc, out btnClearSrc, "添加源目录", "清空源列表");
            var tgtGroup = BuildListGroup("目标目录（同步到这里 / 从这里删除）", out lstTarget,
                out btnAddTgt, out btnClearTgt, "添加目标目录", "清空目标列表");

            btnAddSrc.Click += BtnAddSrc_Click;
            btnClearSrc.Click += BtnClearSrc_Click;
            btnAddTgt.Click += BtnAddTgt_Click;
            btnClearTgt.Click += BtnClearTgt_Click;

            midPanel.Controls.Add(srcGroup, 0, 0);
            midPanel.Controls.Add(tgtGroup, 1, 0);

            // ===== 一键同步快捷区 =====
            var quickPanel = new Panel
            {
                Dock = DockStyle.Top,
                Height = 52,
                BackColor = Color.FromArgb(232, 240, 250),
                Padding = new Padding(16, 8, 16, 6)
            };
            var lblQuickTitle = new Label
            {
                Text = "一键同步：",
                AutoSize = true,
                Location = new Point(16, 15),
                Font = new Font("Microsoft YaHei", 9F, FontStyle.Bold),
                ForeColor = Color.FromArgb(40, 70, 110)
            };
            var lblTarget = new Label
            {
                Text = "同步到：",
                AutoSize = true,
                Location = new Point(100, 15)
            };
            cmbSyncTarget = new ComboBox
            {
                DropDownStyle = ComboBoxStyle.DropDownList,
                Location = new Point(160, 11),
                Size = new Size(300, 26),
                Font = new Font("Microsoft YaHei", 9F)
            };
            btnMirror = MakeQuickButton("① 完全同步（同步全部+删多余）", Color.FromArgb(200, 70, 50), 480);
            btnAddOnly = MakeQuickButton("② 只添加不删除", Color.FromArgb(30, 130, 90), 720);
            btnDeleteOnly = MakeQuickButton("③ 只删除多余", Color.FromArgb(120, 100, 160), 900);
            btnMirror.Click += BtnMirror_Click;
            btnAddOnly.Click += BtnAddOnly_Click;
            btnDeleteOnly.Click += BtnDeleteOnly_Click;
            quickPanel.Controls.Add(lblQuickTitle);
            quickPanel.Controls.Add(lblTarget);
            quickPanel.Controls.Add(cmbSyncTarget);
            quickPanel.Controls.Add(btnMirror);
            quickPanel.Controls.Add(btnAddOnly);
            quickPanel.Controls.Add(btnDeleteOnly);

            // ===== 结果展示区 =====
            var gridPanel = new Panel { Dock = DockStyle.Fill, Padding = new Padding(16, 6, 16, 6) };
            dgv = new DataGridView
            {
                Dock = DockStyle.Fill,
                AllowUserToAddRows = false,
                AllowUserToDeleteRows = false,
                ReadOnly = false,
                AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill,
                BackgroundColor = Color.White,
                BorderStyle = BorderStyle.FixedSingle,
                RowHeadersVisible = false,
                SelectionMode = DataGridViewSelectionMode.FullRowSelect
            };
            dgv.Columns.Add(new DataGridViewTextBoxColumn { Name = "colPath", HeaderText = "相对路径", ReadOnly = true, FillWeight = 60 });
            dgv.Columns.Add(new DataGridViewTextBoxColumn { Name = "colStatus", HeaderText = "状态", ReadOnly = true, FillWeight = 22 });
            var actionCol = new DataGridViewComboBoxColumn
            {
                Name = "colAction",
                HeaderText = "执行操作",
                FillWeight = 18
            };
            actionCol.Items.AddRange(new object[] { "跳过", "复制", "删除" });
            dgv.Columns.Add(actionCol);
            gridPanel.Controls.Add(dgv);

            // ===== 底部控制与状态区 =====
            var bottomPanel = new Panel { Dock = DockStyle.Bottom, Height = 64, Padding = new Padding(16, 8, 16, 12) };
            btnSync = new Button
            {
                Text = "执行同步",
                Size = new Size(120, 36),
                BackColor = Color.FromArgb(28, 150, 90),
                ForeColor = Color.White,
                FlatStyle = FlatStyle.Flat,
                Font = new Font("Microsoft YaHei", 10F, FontStyle.Bold),
                Location = new Point(16, 10)
            };
            btnSync.FlatAppearance.BorderSize = 0;
            btnSync.Click += BtnSync_Click;

            progress = new ProgressBar
            {
                Location = new Point(150, 15),
                Size = new Size(360, 24),
                Style = ProgressBarStyle.Blocks,
                Minimum = 0,
                Maximum = 100
            };
            lblStatus = new Label
            {
                AutoSize = true,
                Text = "就绪：先添加源目录和目标目录，再点击「开始对比」。",
                ForeColor = Color.FromArgb(70, 76, 84),
                Location = new Point(530, 20)
            };
            bottomPanel.Controls.Add(btnSync);
            bottomPanel.Controls.Add(progress);
            bottomPanel.Controls.Add(lblStatus);

            // Dock 顺序：Fill 先加，Top/Bottom 后加，保证填满中间
            Controls.Add(gridPanel);
            Controls.Add(quickPanel);
            Controls.Add(midPanel);
            Controls.Add(topPanel);
            Controls.Add(bottomPanel);
        }

        private static Button MakeQuickButton(string text, Color color, int x)
        {
            var b = new Button
            {
                Text = text,
                AutoSize = true,
                MinimumSize = new Size(180, 32),
                Location = new Point(x, 10),
                BackColor = color,
                ForeColor = Color.White,
                FlatStyle = FlatStyle.Flat,
                Font = new Font("Microsoft YaHei", 9F, FontStyle.Bold),
                Padding = new Padding(6, 0, 6, 0)
            };
            b.FlatAppearance.BorderSize = 0;
            return b;
        }

        private GroupBox BuildListGroup(string title, out ListBox list,
            out Button btnAdd, out Button btnClear, string addText, string clearText)
        {
            var group = new GroupBox
            {
                Text = title,
                Dock = DockStyle.Fill,
                Padding = new Padding(10),
                Font = new Font("Microsoft YaHei", 9F, FontStyle.Bold)
            };

            list = new ListBox
            {
                Dock = DockStyle.Fill,
                IntegralHeight = false,
                Font = new Font("Microsoft YaHei", 9F)
            };

            var btnPanel = new Panel { Dock = DockStyle.Bottom, Height = 40 };
            btnAdd = new Button
            {
                Text = addText,
                Size = new Size(120, 30),
                Location = new Point(0, 4),
                FlatStyle = FlatStyle.Flat,
                BackColor = Color.White
            };
            btnClear = new Button
            {
                Text = clearText,
                Size = new Size(110, 30),
                Location = new Point(130, 4),
                FlatStyle = FlatStyle.Flat,
                BackColor = Color.White
            };
            btnPanel.Controls.Add(btnAdd);
            btnPanel.Controls.Add(btnClear);

            group.Controls.Add(list);
            group.Controls.Add(btnPanel);
            return group;
        }

        // ========== 交互事件 ==========

        private void BtnAddSrc_Click(object sender, EventArgs e) { AddFolder(lstSource); }
        private void BtnClearSrc_Click(object sender, EventArgs e) { lstSource.Items.Clear(); }
        private void BtnAddTgt_Click(object sender, EventArgs e) { AddFolder(lstTarget); }
        private void BtnClearTgt_Click(object sender, EventArgs e) { lstTarget.Items.Clear(); }

        private void AddFolder(ListBox target)
        {
            using (var dlg = new FolderBrowserDialog())
            {
                dlg.Description = "选择文件夹或盘符（可多次添加）";
                dlg.ShowNewFolderButton = false;
                if (dlg.ShowDialog(this) == DialogResult.OK)
                {
                    string path = dlg.SelectedPath;
                    if (string.IsNullOrWhiteSpace(path)) return;
                    if (!ContainsPath(target, path))
                        target.Items.Add(path);
                }
            }
        }

        private static bool ContainsPath(ListBox list, string path)
        {
            foreach (object item in list.Items)
                if (string.Equals(item as string, path, StringComparison.OrdinalIgnoreCase))
                    return true;
            return false;
        }

        private async void BtnCompare_Click(object sender, EventArgs e)
        {
            if (lstSource.Items.Count == 0 || lstTarget.Items.Count == 0)
            {
                MessageBox.Show("请至少添加一个源目录和一个目标目录。", "提示",
                    MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            SetBusy(true, "正在扫描源目录...");
            dgv.Rows.Clear();
            session = null;

            var progressReporter = new Progress<ProgressInfo>(p => UpdateProgress(p));

            try
            {
                var sources = ToPathList(lstSource);
                var targets = ToPathList(lstTarget);

                // 关键点②：扫描放后台线程，避免界面假死
                var srcIndex = await Task.Run(() => SyncEngine.ScanRoots(sources, progressReporter));
                lblStatus.Text = "正在扫描目标目录...";
                var tgtIndex = await Task.Run(() => SyncEngine.ScanRoots(targets, progressReporter));

                lblStatus.Text = "正在对比差异...";
                var items = await Task.Run(() => SyncEngine.Compare(srcIndex, tgtIndex));

                session = new SessionContext
                {
                    Items = items,
                    SourceRoots = sources,
                    TargetRoots = targets
                };

                BindGrid(items);

                int srcOnly = 0, tgtOnly = 0, same = 0;
                foreach (var it in items)
                {
                    if (it.Status == DiffStatus.源独有) srcOnly++;
                    else if (it.Status == DiffStatus.目标独有) tgtOnly++;
                    else same++;
                }
                RefreshTargetCombo();
                lblStatus.Text = string.Format(
                    "对比完成：源独有 {0} 项，目标独有 {1} 项，一致 {2} 项。可逐行选择，或用上方三个「一键同步」按钮。",
                    srcOnly, tgtOnly, same);
                progress.Maximum = 100;
                progress.Value = 100;
                progress.Style = ProgressBarStyle.Blocks;
            }
            catch (Exception ex)
            {
                MessageBox.Show("对比失败：" + ex.Message, "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
                lblStatus.Text = "对比失败：" + ex.Message;
            }
            finally
            {
                SetBusy(false, null);
            }
        }

        private async void BtnSync_Click(object sender, EventArgs e)
        {
            if (session == null || session.Items == null || session.Items.Count == 0)
            {
                MessageBox.Show("请先点击「开始对比」。", "提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            // 把用户在下拉框里的选择回写到数据项
            for (int i = 0; i < dgv.Rows.Count && i < session.Items.Count; i++)
            {
                var cell = dgv.Rows[i].Cells["colAction"].Value;
                string action = cell == null ? "跳过" : cell.ToString();
                if (action == "复制") session.Items[i].Action = SyncAction.复制;
                else if (action == "删除") session.Items[i].Action = SyncAction.删除;
                else session.Items[i].Action = SyncAction.跳过;
            }

            int nCopy = 0, nDelete = 0;
            foreach (var it in session.Items)
            {
                if (it.Action == SyncAction.复制) nCopy++;
                else if (it.Action == SyncAction.删除) nDelete++;
            }

            if (nCopy == 0 && nDelete == 0)
            {
                MessageBox.Show("没有需要执行的操作（全部为「跳过」）。", "提示",
                    MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            var confirm = MessageBox.Show(
                string.Format("即将执行：复制 {0} 项，删除 {1} 项。\n\n删除操作不可恢复，确认继续？", nCopy, nDelete),
                "确认同步", MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
            if (confirm != DialogResult.Yes) return;

            SetBusy(true, "正在同步...");
            var progressReporter = new Progress<ProgressInfo>(p => UpdateProgress(p));

            try
            {
                var result = await Task.Run(() =>
                    SyncEngine.Execute(session.Items, session.TargetRoots, progressReporter));

                string msg = string.Format(
                    "同步完成：\n  复制 {0} 项\n  删除 {1} 项\n  跳过 {2} 项\n  失败 {3} 项",
                    result.Copied, result.Deleted, result.Skipped, result.Failed);
                var icon = result.Failed > 0 ? MessageBoxIcon.Warning : MessageBoxIcon.Information;
                MessageBox.Show(msg, "同步结果", MessageBoxButtons.OK, icon);

                lblStatus.Text = string.Format("同步完成：复制 {0}，删除 {1}，跳过 {2}，失败 {3}。",
                    result.Copied, result.Deleted, result.Skipped, result.Failed);
                RefreshGridColors();
            }
            catch (Exception ex)
            {
                MessageBox.Show("同步失败：" + ex.Message, "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
                lblStatus.Text = "同步失败：" + ex.Message;
            }
            finally
            {
                SetBusy(false, null);
            }
        }

        // ========== 一键同步快捷按钮 ==========

        private void BtnMirror_Click(object sender, EventArgs e) { RunQuickSync(QuickMode.镜像同步, "完全同步"); }
        private void BtnAddOnly_Click(object sender, EventArgs e) { RunQuickSync(QuickMode.只增不删, "只添加不删除"); }
        private void BtnDeleteOnly_Click(object sender, EventArgs e) { RunQuickSync(QuickMode.仅删多余, "只删除多余"); }

        /// <summary>对比完成后把目标目录列表填入下拉框，供一键同步选择落点。</summary>
        private void RefreshTargetCombo()
        {
            cmbSyncTarget.Items.Clear();
            if (session != null && session.TargetRoots != null)
            {
                foreach (string t in session.TargetRoots)
                    cmbSyncTarget.Items.Add(t);
            }
            if (cmbSyncTarget.Items.Count > 0)
                cmbSyncTarget.SelectedIndex = 0;
        }

        /// <summary>
        /// 一键同步：按预设策略批量设置操作 → 确认 → 后台执行 → 汇总。
        /// 复制落点 = 下拉框选中的目标目录（未选则用第一个）。
        /// </summary>
        private async void RunQuickSync(QuickMode mode, string modeName)
        {
            if (session == null || session.Items == null || session.Items.Count == 0)
            {
                MessageBox.Show("请先点击「开始对比」。", "提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            // 按策略批量设置每一行的操作
            SyncEngine.ApplyQuickMode(session.Items, mode);

            int nCopy = 0, nDelete = 0;
            foreach (var it in session.Items)
            {
                if (it.Action == SyncAction.复制) nCopy++;
                else if (it.Action == SyncAction.删除) nDelete++;
            }

            if (nCopy == 0 && nDelete == 0)
            {
                MessageBox.Show("当前没有需要执行的操作。", "提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            string target = cmbSyncTarget.SelectedItem != null
                ? cmbSyncTarget.SelectedItem.ToString()
                : (session.TargetRoots.Count > 0 ? session.TargetRoots[0] : null);

            string summary = string.Format(
                "【{0}】即将执行：\n  复制 {1} 项\n  删除 {2} 项\n\n复制到目标文件夹：{3}\n\n{4}",
                modeName, nCopy, nDelete,
                target ?? "（无目标）",
                nDelete > 0 ? "删除操作不可恢复，确认继续？" : "确认继续？");

            var confirm = MessageBox.Show(summary, "确认一键同步", MessageBoxButtons.YesNo,
                nDelete > 0 ? MessageBoxIcon.Warning : MessageBoxIcon.Question);
            if (confirm != DialogResult.Yes) return;

            SetBusy(true, "正在" + modeName + "...");
            var progressReporter = new Progress<ProgressInfo>(p => UpdateProgress(p));

            try
            {
                // 复制落点固定为选中的目标；删除仍按各条目记录的真实路径
                var targets = new List<string>();
                targets.Add(target);
                var result = await Task.Run(() => SyncEngine.Execute(session.Items, targets, progressReporter));

                string msg = string.Format(
                    "{0}完成：\n  复制 {1} 项\n  删除 {2} 项\n  跳过 {3} 项\n  失败 {4} 项",
                    modeName, result.Copied, result.Deleted, result.Skipped, result.Failed);
                MessageBox.Show(msg, "同步结果", MessageBoxButtons.OK,
                    result.Failed > 0 ? MessageBoxIcon.Warning : MessageBoxIcon.Information);

                lblStatus.Text = string.Format("{0}完成：复制 {1}，删除 {2}，跳过 {3}，失败 {4}。",
                    modeName, result.Copied, result.Deleted, result.Skipped, result.Failed);

                // 一键同步后重新对比，刷新表格为最新状态
                await ReCompareAfterSync(progressReporter);
            }
            catch (Exception ex)
            {
                MessageBox.Show("同步失败：" + ex.Message, "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
                lblStatus.Text = "同步失败：" + ex.Message;
            }
            finally
            {
                SetBusy(false, null);
            }
        }

        /// <summary>一键同步后自动重新扫描对比，让表格反映最新差异。</summary>
        private async Task ReCompareAfterSync(IProgress<ProgressInfo> progressReporter)
        {
            var sources = ToPathList(lstSource);
            var targets = ToPathList(lstTarget);
            var srcIndex = await Task.Run(() => SyncEngine.ScanRoots(sources, progressReporter));
            var tgtIndex = await Task.Run(() => SyncEngine.ScanRoots(targets, progressReporter));
            var items = await Task.Run(() => SyncEngine.Compare(srcIndex, tgtIndex));
            session.Items = items;
            BindGrid(items);
        }

        private void BindGrid(List<DiffItem> items)
        {
            dgv.Rows.Clear();
            foreach (var item in items)
            {
                int row = dgv.Rows.Add();
                dgv.Rows[row].Cells["colPath"].Value = item.RelativePath;
                dgv.Rows[row].Cells["colStatus"].Value = item.Status.ToString();
                dgv.Rows[row].Cells["colAction"].Value = "跳过";
            }
            RefreshGridColors();
        }

        private void RefreshGridColors()
        {
            if (session == null) return;
            for (int i = 0; i < dgv.Rows.Count && i < session.Items.Count; i++)
            {
                var it = session.Items[i];
                var statusCell = dgv.Rows[i].Cells["colStatus"];
                if (it.Status == DiffStatus.源独有)
                    statusCell.Style.ForeColor = Color.FromArgb(200, 80, 30);
                else if (it.Status == DiffStatus.目标独有)
                    statusCell.Style.ForeColor = Color.FromArgb(30, 110, 190);
                else
                    statusCell.Style.ForeColor = Color.FromArgb(120, 126, 134);
            }
        }

        // IProgress<T> 的回调由 Progress<T> 自动封送回 UI 线程，可安全更新控件
        private void UpdateProgress(ProgressInfo p)
        {
            if (p.Total > 0)
            {
                progress.Style = ProgressBarStyle.Blocks;
                progress.Maximum = p.Total < 1 ? 1 : p.Total;
                progress.Value = Math.Min(p.Done, progress.Maximum);
            }
            else
            {
                progress.Style = ProgressBarStyle.Marquee;
                progress.MarqueeAnimationSpeed = 30;
            }
            if (!string.IsNullOrEmpty(p.Phase))
                lblStatus.Text = p.Phase;
            else
                lblStatus.Text = string.Format("已处理 {0} 项...", p.Done);
        }

        private void SetBusy(bool busy, string status)
        {
            btnCompare.Enabled = !busy;
            btnSync.Enabled = !busy;
            btnMirror.Enabled = !busy;
            btnAddOnly.Enabled = !busy;
            btnDeleteOnly.Enabled = !busy;
            cmbSyncTarget.Enabled = !busy;
            btnAddSrc.Enabled = !busy;
            btnClearSrc.Enabled = !busy;
            btnAddTgt.Enabled = !busy;
            btnClearTgt.Enabled = !busy;
            dgv.Enabled = !busy;
            if (!string.IsNullOrEmpty(status))
                lblStatus.Text = status;
            Cursor = busy ? Cursors.WaitCursor : Cursors.Default;
        }

        private static List<string> ToPathList(ListBox list)
        {
            var result = new List<string>();
            foreach (object item in list.Items)
                result.Add(item.ToString());
            return result;
        }
    }
}
