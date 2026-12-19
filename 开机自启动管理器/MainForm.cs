using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;
using Microsoft.Win32;

namespace StartupManager
{
    public class MainForm : Form
    {
        // 控件字段(与原版一致)
        CheckBox chkSelf;
        Button btnRefresh, btnAddExe, btnOpenDir;
        TextBox txtSearch;
        ListView lvApps;
        Button btnAddSelected;
        CheckBox chkSystem;
        ListView lvStartup;
        Button btnEnable, btnDisable, btnRemove, btnOpenItemDir;
        ToolStripStatusLabel lblStatus;
        MenuStrip menu;
        ToolStripMenuItem mLang, mAbout;

        List<AppInfo> allApps = new List<AppInfo>();
        List<StartupEntry> startupEntries = new List<StartupEntry>();

        static readonly Color Blue = Color.FromArgb(0, 120, 215);

        public MainForm()
        {
            BuildUi();
        }

        void BuildUi()
        {
            Text = Loc.T("title");
            StartPosition = FormStartPosition.CenterScreen;
            Size = new Size(1080, 680);
            MinimumSize = new Size(900, 560);
            try { Font = new Font(Loc.Font, 9F); } catch { }
            BackColor = Color.White;
            try { Icon = System.Drawing.Icon.ExtractAssociatedIcon(StartupService.ExePath); } catch { }
            RightToLeft = Loc.IsRtl ? RightToLeft.Yes : RightToLeft.No;
            RightToLeftLayout = Loc.IsRtl;

            // 菜单栏
            menu = new MenuStrip { Dock = DockStyle.Top };
            mLang = new ToolStripMenuItem(Loc.T("m_lang"));
            mAbout = new ToolStripMenuItem(Loc.T("m_about"));
            for (int i = 0; i < Loc.Count; i++)
            {
                var item = new ToolStripMenuItem(Loc.Names[i]);
                item.Tag = i;
                item.Checked = (i == Loc.Current);
                item.Click += LangItem_Click;
                mLang.DropDownItems.Add(item);
            }
            var auto = new ToolStripMenuItem(Loc.T("m_auto"));
            auto.Tag = "auto";
            auto.Click += LangAuto_Click;
            mLang.DropDownItems.Add(auto);
            mLang.DropDownItems.Add(new ToolStripSeparator());
            mAbout.Click += MAbout_Click;
            menu.Items.Add(mLang);
            menu.Items.Add(mAbout);
            menu.RightToLeft = Loc.IsRtl ? RightToLeft.Yes : RightToLeft.No;

            // 顶部工具条
            Panel bar = new Panel { Dock = DockStyle.Top, Height = 48, Padding = new Padding(10, 8, 10, 8) };
            chkSelf = new CheckBox { Text = Loc.T("chk_self"), AutoSize = true, Location = new Point(14, 14) };
            chkSelf.Checked = StartupService.IsSelfStartupEnabled();
            chkSelf.CheckedChanged += ChkSelf_CheckedChanged;
            btnRefresh = MakeButton(Loc.T("btn_refresh"), 200, 8, 130, 32);
            btnRefresh.Click += BtnRefresh_Click;
            btnAddExe = MakeButton(Loc.T("btn_add_exe"), 340, 8, 150, 32);
            btnAddExe.Click += BtnAddExe_Click;
            btnOpenDir = MakeButton(Loc.T("btn_open_dir"), 500, 8, 170, 32);
            btnOpenDir.Click += BtnOpenDir_Click;
            bar.Controls.Add(chkSelf);
            bar.Controls.Add(btnRefresh);
            bar.Controls.Add(btnAddExe);
            bar.Controls.Add(btnOpenDir);

            // 左栏: 已安装应用(用 TableLayoutPanel 显式行, 避免停靠遮挡)
            var leftGrid = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                ColumnCount = 1,
                RowCount = 4,
                Padding = new Padding(8)
            };
            leftGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 26F)); // 标题
            leftGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 34F)); // 搜索
            leftGrid.RowStyles.Add(new RowStyle(SizeType.Percent, 100F)); // 列表
            leftGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 44F)); // 按钮
            var lblApps = new Label { Text = Loc.T("grp_apps"), Dock = DockStyle.Fill,
                                      Font = new Font(Font, FontStyle.Bold), TextAlign = ContentAlignment.MiddleLeft };
            txtSearch = new TextBox { Dock = DockStyle.Fill, Margin = new Padding(0, 2, 0, 2) };
            txtSearch.TextChanged += TxtSearch_TextChanged;
            lvApps = MakeAppListView();
            btnAddSelected = MakeButton(Loc.T("btn_add_selected"), 0, 0, 260, 34);
            btnAddSelected.Dock = DockStyle.Fill;
            btnAddSelected.Click += BtnAddSelected_Click;
            leftGrid.Controls.Add(lblApps, 0, 0);
            leftGrid.Controls.Add(txtSearch, 0, 1);
            leftGrid.Controls.Add(lvApps, 0, 2);
            leftGrid.Controls.Add(btnAddSelected, 0, 3);

            // 右栏: 当前启动项
            var rightGrid = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                ColumnCount = 1,
                RowCount = 4,
                Padding = new Padding(8)
            };
            rightGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 26F));
            rightGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 26F));
            rightGrid.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
            rightGrid.RowStyles.Add(new RowStyle(SizeType.Absolute, 44F));
            var lblStartup = new Label { Text = Loc.T("grp_startup"), Dock = DockStyle.Fill,
                                         Font = new Font(Font, FontStyle.Bold), TextAlign = ContentAlignment.MiddleLeft };
            chkSystem = new CheckBox { Text = Loc.T("chk_system"), Dock = DockStyle.Fill, AutoSize = false };
            chkSystem.CheckedChanged += ChkSystem_CheckedChanged;
            lvStartup = MakeStartupListView();
            var btnPanel = new Panel { Dock = DockStyle.Fill };
            btnEnable = MakeButton(Loc.T("btn_enable"), 2, 5, 78, 30);
            btnDisable = MakeButton(Loc.T("btn_disable"), 84, 5, 78, 30);
            btnRemove = MakeButton(Loc.T("btn_remove"), 166, 5, 70, 30);
            btnOpenItemDir = MakeButton(Loc.T("btn_open_item_dir"), 240, 5, 118, 30);
            btnEnable.Click += BtnEnable_Click;
            btnDisable.Click += BtnDisable_Click;
            btnRemove.Click += BtnRemove_Click;
            btnOpenItemDir.Click += BtnOpenItemDir_Click;
            btnPanel.Controls.Add(btnEnable);
            btnPanel.Controls.Add(btnDisable);
            btnPanel.Controls.Add(btnRemove);
            btnPanel.Controls.Add(btnOpenItemDir);
            rightGrid.Controls.Add(lblStartup, 0, 0);
            rightGrid.Controls.Add(chkSystem, 0, 1);
            rightGrid.Controls.Add(lvStartup, 0, 2);
            rightGrid.Controls.Add(btnPanel, 0, 3);

            // 主体两栏
            var split = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                ColumnCount = 2,
                RowCount = 1,
                Padding = new Padding(4, 4, 4, 4)
            };
            split.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 62F));
            split.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 38F));
            split.RowStyles.Add(new RowStyle(SizeType.Percent, 100F));
            split.Controls.Add(leftGrid, 0, 0);
            split.Controls.Add(rightGrid, 1, 0);

            // 状态栏
            StatusStrip status = new StatusStrip();
            lblStatus = new ToolStripStatusLabel { Text = Loc.T("st_ready"), Spring = true,
                                                   TextAlign = ContentAlignment.MiddleLeft };
            status.Items.Add(lblStatus);
            status.Dock = DockStyle.Bottom;

            // 按停靠 z 逆序添加: 先 Fill 的中心, 再 Top/Bottom, 最后 menu 置于最顶
            Controls.Add(split);
            Controls.Add(bar);
            Controls.Add(status);
            Controls.Add(menu);
            MainMenuStrip = menu;

            Shown += MainForm_Shown;
            UpdateStartupButtons();
        }

        ListView MakeAppListView()
        {
            var lv = new ListView
            {
                Dock = DockStyle.Fill,
                View = View.Details,
                FullRowSelect = true,
                CheckBoxes = true,
                MultiSelect = false,
                HideSelection = false
            };
            lv.Columns.Add(Loc.T("col_name"), 210);
            lv.Columns.Add(Loc.T("col_path"), 460);
            lv.Columns.Add(Loc.T("col_source"), 80);
            try { lv.Font = new Font(Loc.Font, 9F); } catch { }
            if (Loc.IsRtl) lv.RightToLeft = RightToLeft.Yes;
            return lv;
        }

        ListView MakeStartupListView()
        {
            var lv = new ListView
            {
                Dock = DockStyle.Fill,
                View = View.Details,
                FullRowSelect = true,
                MultiSelect = false,
                HideSelection = false
            };
            lv.Columns.Add(Loc.T("col_status"), 70);
            lv.Columns.Add(Loc.T("col_startname"), 150);
            lv.Columns.Add(Loc.T("col_command"), 330);
            lv.Columns.Add(Loc.T("col_level"), 80);
            try { lv.Font = new Font(Loc.Font, 9F); } catch { }
            if (Loc.IsRtl) lv.RightToLeft = RightToLeft.Yes;
            return lv;
        }

        Button MakeButton(string text, int x, int y, int w, int h)
        {
            return new Button
            {
                Text = text,
                Location = new Point(x, y),
                Size = new Size(w, h),
                BackColor = Blue,
                ForeColor = Color.White,
                FlatStyle = FlatStyle.Flat,
                UseVisualStyleBackColor = false
            };
        }

        void ApplyRtl(Control c)
        {
            if (Loc.IsRtl)
                c.RightToLeft = RightToLeft.Yes;
        }

        // ===== 语言切换 =====
        void LangItem_Click(object sender, EventArgs e)
        {
            var item = sender as ToolStripMenuItem;
            if (item == null || !(item.Tag is int)) return;
            int idx = (int)item.Tag;
            if (idx < 0 || idx >= Loc.Count) return;
            SaveLanguage(Loc.Tags[idx]);
            RestartWithLanguage(Loc.Tags[idx]);
        }

        void LangAuto_Click(object sender, EventArgs e)
        {
            SaveLanguage("");
            RestartWithLanguage("");
        }

        void SaveLanguage(string tag)
        {
            try
            {
                var dir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                    "Xuanhhx", "StartupManager");
                Directory.CreateDirectory(dir);
                File.WriteAllText(Path.Combine(dir, "lang.txt"), tag, new System.Text.UTF8Encoding(false));
                using (var k = Registry.CurrentUser.CreateSubKey(@"Software\Xuanhhx\StartupManager", true))
                    if (k != null) k.SetValue("Language", tag, RegistryValueKind.String);
            }
            catch { }
        }

        void RestartWithLanguage(string tag)
        {
            try
            {
                var psi = new ProcessStartInfo(StartupService.ExePath);
                if (!string.IsNullOrEmpty(tag)) psi.Arguments = "--lang=" + tag;
                Process.Start(psi);
            }
            catch { }
            Close();
        }

        void MAbout_Click(object sender, EventArgs e)
        {
            using (var dlg = new AboutDialog())
                dlg.ShowDialog(this);
        }

        // ===== 扫描与筛选 =====
        void MainForm_Shown(object sender, EventArgs e)
        {
            SetStatus(Loc.T("st_scanning"));
            Application.DoEvents();
            RefreshApps();
            RefreshStartupList();
            SetStatus(Loc.T("st_scandone") + allApps.Count.ToString() + Loc.T("st_appsdot"));
        }

        void RefreshApps()
        {
            allApps = AppScanner.ScanInstalledApps().Values.OrderBy(a => a.Name).ToList();
            ApplySearchFilter();
        }

        void ApplySearchFilter()
        {
            lvApps.BeginUpdate();
            lvApps.Items.Clear();
            string q = (txtSearch.Text ?? "").Trim();
            int shown = 0;
            foreach (var app in allApps)
            {
                if (q.Length > 0 &&
                    app.Name.IndexOf(q, StringComparison.OrdinalIgnoreCase) < 0 &&
                    (app.ExePath ?? "").IndexOf(q, StringComparison.OrdinalIgnoreCase) < 0)
                    continue;
                var li = new ListViewItem(app.Name);
                li.SubItems.Add(app.ExePath ?? "");
                li.SubItems.Add(app.Source ?? "");
                li.Tag = app;
                lvApps.Items.Add(li);
                shown++;
            }
            lvApps.EndUpdate();
            if (q.Length > 0)
                SetStatus(Loc.T("st_installed") + allApps.Count.ToString() +
                          Loc.T("st_show") + shown.ToString() + Loc.T("st_match"));
        }

        void TxtSearch_TextChanged(object sender, EventArgs e) { ApplySearchFilter(); }

        void BtnRefresh_Click(object sender, EventArgs e)
        {
            SetStatus(Loc.T("st_scanning"));
            Application.DoEvents();
            RefreshApps();
            RefreshStartupList();
            SetStatus(Loc.T("st_scandone") + allApps.Count.ToString() + Loc.T("st_appsdot"));
        }

        // ===== 添加启动项 =====
        void BtnAddSelected_Click(object sender, EventArgs e)
        {
            var selected = new List<AppInfo>();
            foreach (ListViewItem li in lvApps.Items)
                if (li.Checked && li.Tag is AppInfo) selected.Add((AppInfo)li.Tag);
            if (selected.Count == 0)
            {
                MessageBox.Show(this, Loc.T("err_select_first"), Loc.T("msg_tip"),
                    MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            int succ = 0, fail = 0;
            var failedNames = new List<string>();
            foreach (var app in selected)
            {
                string name = SanitizeName(app.Name);
                string cmd = "\"" + app.ExePath + "\"";
                if (StartupService.AddUserEntry(name, cmd)) succ++;
                else { fail++; failedNames.Add(app.Name); }
            }
            RefreshStartupList();
            string msg;
            if (fail == 0)
                msg = Loc.T("st_added") + succ.ToString() + Loc.T("st_items");
            else
                msg = Loc.T("st_succ") + succ.ToString() + Loc.T("st_failed") +
                      fail.ToString() + Loc.T("st_ncolon") +
                      string.Join(Loc.T("sep_dun"), failedNames) + Loc.T("st_dot");
            MessageBox.Show(this, msg, Loc.T("dlg_add_done"), MessageBoxButtons.OK, MessageBoxIcon.Information);
        }

        static string SanitizeName(string s)
        {
            if (string.IsNullOrWhiteSpace(s)) return "App";
            foreach (char c in Path.GetInvalidFileNameChars())
                s = s.Replace(c, '_');
            return s;
        }

        void BtnAddExe_Click(object sender, EventArgs e)
        {
            using (var ofd = new OpenFileDialog())
            {
                ofd.Title = Loc.T("dlg_pick_exe");
                ofd.Filter = Loc.T("filter_exe");
                if (ofd.ShowDialog(this) != DialogResult.OK) return;
                string name = SanitizeName(Path.GetFileNameWithoutExtension(ofd.FileName));
                string cmd = "\"" + ofd.FileName + "\"";
                if (StartupService.AddUserEntry(name, cmd))
                {
                    RefreshStartupList();
                    SetStatus(Loc.T("st_updated"));
                }
            }
        }

        void BtnOpenDir_Click(object sender, EventArgs e)
        {
            OpenExplorer(Path.GetDirectoryName(StartupService.ExePath));
        }

        void ChkSelf_CheckedChanged(object sender, EventArgs e)
        {
            bool want = chkSelf.Checked;
            if (!StartupService.SetSelfStartup(want))
            {
                MessageBox.Show(this, Loc.T("err_self_fail"), Loc.T("msg_tip"),
                    MessageBoxButtons.OK, MessageBoxIcon.Warning);
                chkSelf.CheckedChanged -= ChkSelf_CheckedChanged;
                chkSelf.Checked = !want;
                chkSelf.CheckedChanged += ChkSelf_CheckedChanged;
            }
        }

        // ===== 启动项列表 =====
        void RefreshStartupList()
        {
            startupEntries = StartupService.GetUserEntries();
            if (chkSystem.Checked)
                startupEntries.AddRange(StartupService.GetSystemEntries());
            lvStartup.BeginUpdate();
            lvStartup.Items.Clear();
            foreach (var en in startupEntries)
            {
                var li = new ListViewItem(en.Enabled ? Loc.T("btn_enable") : Loc.T("st_disabled"));
                li.SubItems.Add(en.Name);
                li.SubItems.Add(en.Command);
                li.SubItems.Add(en.IsSystemLevel ? Loc.T("lvl_systemlevel") :
                                (en.IsFromBackup ? Loc.T("lvl_backup") : Loc.T("lvl_user")));
                li.Tag = en;
                lvStartup.Items.Add(li);
            }
            lvStartup.EndUpdate();
            UpdateStartupButtons();
        }

        void ChkSystem_CheckedChanged(object sender, EventArgs e) { RefreshStartupList(); }

        StartupEntry SelectedStartup()
        {
            if (lvStartup.SelectedItems.Count == 0) return null;
            return lvStartup.SelectedItems[0].Tag as StartupEntry;
        }

        void UpdateStartupButtons()
        {
            var en = SelectedStartup();
            bool has = en != null;
            btnEnable.Enabled = has && !en.Enabled;
            btnDisable.Enabled = has && en.Enabled;
            btnRemove.Enabled = has;
            btnOpenItemDir.Enabled = has;
        }

        void BtnEnable_Click(object sender, EventArgs e)
        {
            var en = SelectedStartup();
            if (en == null || en.Enabled) return;
            bool ok = en.IsSystemLevel ? StartupService.EnableUserEntry(en.Name) : StartupService.EnableUserEntry(en.Name);
            if (ok) { RefreshStartupList(); SetStatus(Loc.T("st_updated")); }
        }

        void BtnDisable_Click(object sender, EventArgs e)
        {
            var en = SelectedStartup();
            if (en == null || !en.Enabled) return;
            if (en.IsSystemLevel)
            {
                MessageBox.Show(this, Loc.T("err_rm_sys1") + en.Name + Loc.T("err_rm_sys2"),
                    Loc.T("err_perm"), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (StartupService.DisableUserEntry(en.Name))
            { RefreshStartupList(); SetStatus(Loc.T("st_updated")); }
        }

        void BtnRemove_Click(object sender, EventArgs e)
        {
            var en = SelectedStartup();
            if (en == null) return;
            if (en.IsSystemLevel)
            {
                if (!StartupService.IsAdmin || !StartupService.RemoveSystemEntry(en.Name))
                {
                    MessageBox.Show(this, Loc.T("err_rm_sys1") + en.Name + Loc.T("err_rm_sys2"),
                        Loc.T("err_perm"), MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    return;
                }
            }
            else
            {
                StartupService.RemoveUserEntry(en.Name, en.IsFromBackup);
            }
            RefreshStartupList();
            SetStatus(Loc.T("st_updated"));
        }

        void BtnOpenItemDir_Click(object sender, EventArgs e)
        {
            var en = SelectedStartup();
            if (en == null) return;
            string p = en.DisplayPath;
            if (!string.IsNullOrEmpty(p) && File.Exists(p))
                OpenExplorer(Path.GetDirectoryName(p));
            else
                OpenExplorer(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles));
        }

        void OpenExplorer(string dir)
        {
            if (string.IsNullOrEmpty(dir) || !Directory.Exists(dir)) return;
            try { Process.Start("explorer.exe", dir); } catch { }
        }

        void SetStatus(string text) { lblStatus.Text = text; }
    }
}
