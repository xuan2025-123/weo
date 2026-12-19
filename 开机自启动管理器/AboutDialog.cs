using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;

namespace StartupManager
{
    public class AboutDialog : Form
    {
        public const string Author = "Xuanhhx";
        public const string RepoUrl = "https://github.com/xuanhhx/system-tools-manager";
        public const string AppVersion = "2.0.0";

        public AboutDialog()
        {
            Text = Loc.T("a_title");
            FormBorderStyle = FormBorderStyle.FixedDialog;
            StartPosition = FormStartPosition.CenterParent;
            Size = new Size(460, 300);
            MinimumSize = MaximumSize = Size;
            ShowInTaskbar = false;
            try { Font = new Font(Loc.Font, 9F); } catch { }
            if (Loc.IsRtl) RightToLeft = RightToLeft.Yes;
            try { Icon = System.Drawing.Icon.ExtractAssociatedIcon(StartupService.ExePath); } catch { }

            var name = new Label
            {
                Text = Loc.T("title"),
                Font = new Font(Font, FontStyle.Bold),
                AutoSize = true,
                Location = new Point(24, 24)
            };
            var ver = new Label
            {
                Text = Loc.T("a_ver") + " " + AppVersion,
                AutoSize = true,
                Location = new Point(24, 54)
            };
            var desc = new Label
            {
                Text = Loc.T("a_desc"),
                AutoSize = true,
                MaximumSize = new Size(400, 60),
                Location = new Point(24, 84)
            };
            var author = new Label
            {
                Text = Loc.T("a_author") + ": " + Author,
                AutoSize = true,
                Location = new Point(24, 150)
            };
            var repoLbl = new Label
            {
                Text = Loc.T("a_repo") + ": " + RepoUrl,
                AutoSize = true,
                ForeColor = Color.FromArgb(0, 102, 204),
                Cursor = Cursors.Hand,
                Location = new Point(24, 180)
            };
            repoLbl.Click += (s, e) =>
            {
                try { Process.Start(new ProcessStartInfo(RepoUrl) { UseShellExecute = true }); } catch { }
            };
            var ok = new Button
            {
                Text = Loc.T("a_ok"),
                Size = new Size(100, 32),
                Location = new Point(340, 230),
                DialogResult = DialogResult.OK
            };
            Controls.Add(name);
            Controls.Add(ver);
            Controls.Add(desc);
            Controls.Add(author);
            Controls.Add(repoLbl);
            Controls.Add(ok);
            AcceptButton = ok;
            CancelButton = ok;
        }
    }
}
