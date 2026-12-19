"""
文件属性工具 v2.0 - PyQt5 多语言版
==================================
支持 23 个 BCP 47 语言/地区变体、RTL（ar-SA）、作者署名与仓库链接。
保留原版全部功能：查看/修改文件属性、显示系统文件、快捷操作、文件夹选项。
作者: Xuanhhx
仓库: https://github.com/xuanhhx/fileattrtool
"""
import os
import sys
import stat
import json
import ctypes
from pathlib import Path
from datetime import datetime

from PyQt5.QtWidgets import (
    QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
    QLabel, QPushButton, QCheckBox, QTreeWidget, QTreeWidgetItem,
    QLineEdit, QGroupBox, QMessageBox, QFileDialog, QStatusBar, QDialog,
    QAction,
)
from PyQt5.QtCore import Qt, QUrl
from PyQt5.QtGui import QColor, QBrush, QIcon, QFont, QDesktopServices

from locales import LOCALES, TAGS, FALLBACK, AUTHOR, REPO_URL


# ---------------------------------------------------------------------------
# 通用辅助
# ---------------------------------------------------------------------------
def resource_path(relative_path):
    """获取资源绝对路径，兼容 PyInstaller 单文件模式。"""
    if getattr(sys, 'frozen', False) and hasattr(sys, '_MEIPASS'):
        base_path = sys._MEIPASS
    else:
        base_path = os.path.dirname(os.path.abspath(__file__))
    return os.path.join(base_path, relative_path)


# ---------------------------------------------------------------------------
# 多语言状态
# ---------------------------------------------------------------------------
class LangState(object):
    def __init__(self, tag='zh-CN'):
        self.tag = tag
        self.data = LOCALES.get(tag, LOCALES['zh-CN'])

    def set(self, tag):
        if tag in LOCALES:
            self.tag = tag
            self.data = LOCALES[tag]
            return True
        return False

    def t(self, key):
        v = self.data.get(key)
        if v is None:
            v = LOCALES['en-US'].get(key, key)
        return v

    def fmt(self, key, *args):
        try:
            return self.t(key) % args
        except Exception:
            return self.t(key)


LANG = LangState()


def TR(key):
    return LANG.t(key)


def TF(key, *args):
    return LANG.fmt(key, *args)


def normalize_tag(tag):
    """把任意 BCP 47 标签归一到 23 个受支持标签之一。"""
    if not tag:
        return None
    low = tag.strip().lower().replace('_', '-')
    if low in FALLBACK:
        return FALLBACK[low]
    if low in LOCALES:
        return low
    parts = low.split('-')
    for i in range(len(parts) - 1, 0, -1):
        prefix = '-'.join(parts[:i])
        if prefix in FALLBACK:
            return FALLBACK[prefix]
    return None


def detect_system_lang():
    try:
        buf = ctypes.create_unicode_buffer(85)
        if ctypes.windll.kernel32.GetUserDefaultLocaleName(buf, 85) > 0:
            return normalize_tag(buf.value)
    except Exception:
        pass
    return None


def config_path():
    base = os.environ.get('LOCALAPPDATA') or os.path.expanduser('~')
    folder = os.path.join(base, 'Xuanhhx', 'FileAttrTool')
    try:
        os.makedirs(folder, exist_ok=True)
    except Exception:
        pass
    return os.path.join(folder, 'lang.txt')


def load_saved_lang():
    # 1) 配置文件（与 v1 共用，运行时切换语言会写这里）
    try:
        with open(config_path(), 'r', encoding='utf-8-sig') as f:
            tag = normalize_tag(f.read().strip())
            if tag:
                return tag
    except Exception:
        pass
    # 2) 注册表
    try:
        import winreg
        key = winreg.OpenKey(winreg.HKEY_CURRENT_USER,
                             r'Software\Xuanhhx\FileAttrTool')
        val, _ = winreg.QueryValueEx(key, 'Language')
        winreg.CloseKey(key)
        tag = normalize_tag(val)
        if tag:
            return tag
    except Exception:
        pass
    return None


def save_lang(tag):
    try:
        with open(config_path(), 'w', encoding='utf-8') as f:
            f.write(tag)
    except Exception:
        pass
    try:
        import winreg
        key = winreg.CreateKey(winreg.HKEY_CURRENT_USER,
                               r'Software\Xuanhhx\FileAttrTool')
        winreg.SetValueEx(key, 'Language', 0, winreg.REG_SZ, tag)
        winreg.CloseKey(key)
    except Exception:
        pass


def diagnostics():
    """--list-langs / --dump-lang 诊断输出，写文件避免 GBK 控制台乱码。"""
    dump_tag = None
    list_langs = False
    for arg in sys.argv[1:]:
        if arg == '--list-langs':
            list_langs = True
        elif arg.startswith('--dump-lang'):
            if '=' in arg:
                dump_tag = arg.split('=', 1)[1]
            else:
                i = sys.argv.index(arg)
                if i + 1 < len(sys.argv):
                    dump_tag = sys.argv[i + 1]
    if not list_langs and not dump_tag:
        return False

    out = os.environ.get('FAT2_DUMP_FILE') or os.path.join(
        os.environ.get('TEMP', '.'), 'fileattr_v2_lang_dump.txt')
    if list_langs:
        text = '\n'.join('%s\t%s' % (t, LOCALES[t]['name']) for t in TAGS)
    else:
        tag = normalize_tag(dump_tag)
        if not tag:
            text = 'UNKNOWN_TAG\t%s' % dump_tag
        else:
            LANG.set(tag)
            text = json.dumps({'tag': tag, 'data': LANG.data},
                              ensure_ascii=False, indent=2)
    try:
        with open(out, 'w', encoding='utf-8') as f:
            f.write(text)
    except Exception:
        pass
    return True


def init_lang():
    """命令行 --lang= 优先，其次配置文件/注册表，最后跟随系统。"""
    for arg in sys.argv[1:]:
        if arg.startswith('--lang='):
            tag = normalize_tag(arg[7:])
            if tag:
                LANG.set(tag)
                return
    saved = load_saved_lang()
    if saved:
        LANG.set(saved)
        return
    system = detect_system_lang()
    if system:
        LANG.set(system)


def app_font():
    """按语言选择字体，避免 ja/ko/zh 出现豆腐块。"""
    family = LANG.data.get('font') or 'Segoe UI'
    return QFont(family, 9)


# ---------------------------------------------------------------------------
# 关于对话框
# ---------------------------------------------------------------------------
class AboutDialog(QDialog):
    def __init__(self, parent=None):
        super().__init__(parent)
        self.setWindowTitle(TR('menu_about'))
        self.setWindowIcon(QIcon(resource_path('fileattr_v2.ico')))
        self.setModal(True)
        self.setFixedSize(560, 270)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(24, 18, 24, 18)
        layout.setSpacing(10)

        title = QLabel(TR('title'))
        title.setFont(QFont(app_font().family(), 14, QFont.Bold))
        layout.addWidget(title)

        desc = QLabel(TR('a_desc'))
        desc.setWordWrap(True)
        layout.addWidget(desc)

        author = QLabel('%s: %s' % (TR('a_author'), AUTHOR))
        layout.addWidget(author)

        repo_label = QLabel('%s: <a href="%s" style="color:%s;">%s</a>' % (
            TR('a_repo'), REPO_URL, '#0068c4', REPO_URL))
        repo_label.setOpenExternalLinks(True)
        repo_label.linkActivated.connect(lambda url: QDesktopServices.openUrl(QUrl(url)))
        layout.addWidget(repo_label)

        layout.addStretch()
        btn_ok = QPushButton(TR('a_ok'))
        btn_ok.setFixedWidth(100)
        btn_ok.clicked.connect(self.accept)
        layout.addWidget(btn_ok, alignment=Qt.AlignRight)

        self.setFont(app_font())


# ---------------------------------------------------------------------------
# 主窗口
# ---------------------------------------------------------------------------
class FileAttrTool(QMainWindow):
    def __init__(self):
        super().__init__()
        self.show_system_files = False
        self.current_directory = os.getcwd()
        self.lang_actions = {}
        self.init_ui()
        self.apply_language(LANG.tag, save=False)

    # ---- 界面构建 ---------------------------------------------------------
    def init_ui(self):
        self.setWindowTitle(TR('title'))
        self.setGeometry(100, 100, 1100, 700)
        self.setWindowIcon(QIcon(resource_path('fileattr_v2.ico')))

        central_widget = QWidget()
        self.setCentralWidget(central_widget)
        main_layout = QVBoxLayout(central_widget)

        toolbar_layout = QHBoxLayout()
        self.lbl_dir = QLabel()
        toolbar_layout.addWidget(self.lbl_dir)
        self.dir_entry = QLineEdit(self.current_directory)
        self.dir_entry.returnPressed.connect(self.load_directory)
        toolbar_layout.addWidget(self.dir_entry)

        self.btn_browse = QPushButton()
        self.btn_browse.clicked.connect(self.browse_directory)
        toolbar_layout.addWidget(self.btn_browse)

        self.btn_refresh = QPushButton()
        self.btn_refresh.clicked.connect(self.load_directory)
        toolbar_layout.addWidget(self.btn_refresh)

        toolbar_layout.addSpacing(20)

        self.chk_system_files = QCheckBox()
        self.chk_system_files.setChecked(False)
        self.chk_system_files.stateChanged.connect(self.toggle_system_files)
        toolbar_layout.addWidget(self.chk_system_files)

        toolbar_layout.addSpacing(20)

        self.btn_folder_options = QPushButton()
        self.btn_folder_options.clicked.connect(self.open_folder_options)
        toolbar_layout.addWidget(self.btn_folder_options)

        toolbar_layout.addStretch()
        main_layout.addLayout(toolbar_layout)

        middle_layout = QHBoxLayout()

        self.list_group = QGroupBox()
        list_layout = QVBoxLayout(self.list_group)
        self.file_tree = QTreeWidget()
        self.file_tree.setHeaderLabels(['', '', '', '', ''])
        self.file_tree.setColumnWidth(0, 280)
        self.file_tree.setColumnWidth(1, 100)
        self.file_tree.setColumnWidth(2, 80)
        self.file_tree.setColumnWidth(3, 120)
        self.file_tree.setColumnWidth(4, 160)
        self.file_tree.itemDoubleClicked.connect(self.on_double_click)
        self.file_tree.itemSelectionChanged.connect(self.on_selection_changed)
        list_layout.addWidget(self.file_tree)
        middle_layout.addWidget(self.list_group, stretch=3)

        self.attr_group = QGroupBox()
        attr_layout = QVBoxLayout(self.attr_group)
        self.chk_readonly = QCheckBox()
        self.chk_hidden = QCheckBox()
        self.chk_system = QCheckBox()
        self.chk_archive = QCheckBox()
        for w in (self.chk_readonly, self.chk_hidden, self.chk_system, self.chk_archive):
            attr_layout.addWidget(w)
        attr_layout.addSpacing(20)

        self.btn_apply = QPushButton()
        self.btn_apply.clicked.connect(self.apply_attributes)
        attr_layout.addWidget(self.btn_apply)

        self.btn_clear = QPushButton()
        self.btn_clear.clicked.connect(self.clear_selection)
        attr_layout.addWidget(self.btn_clear)

        attr_layout.addSpacing(20)
        self.lbl_quick = QLabel()
        attr_layout.addWidget(self.lbl_quick)

        self.btn_hide = QPushButton()
        self.btn_hide.clicked.connect(lambda: self.quick_apply('hidden'))
        attr_layout.addWidget(self.btn_hide)

        self.btn_unhide = QPushButton()
        self.btn_unhide.clicked.connect(lambda: self.quick_apply('unhidden'))
        attr_layout.addWidget(self.btn_unhide)

        self.btn_readonly = QPushButton()
        self.btn_readonly.clicked.connect(lambda: self.quick_apply('readonly'))
        attr_layout.addWidget(self.btn_readonly)

        self.btn_unreadonly = QPushButton()
        self.btn_unreadonly.clicked.connect(lambda: self.quick_apply('unreadonly'))
        attr_layout.addWidget(self.btn_unreadonly)

        attr_layout.addSpacing(20)

        self.tip1 = QLabel()
        self.tip1.setStyleSheet('color: gray;')
        attr_layout.addWidget(self.tip1)

        self.tip2 = QLabel()
        self.tip2.setStyleSheet('color: red;')
        attr_layout.addWidget(self.tip2)

        attr_layout.addStretch()
        middle_layout.addWidget(self.attr_group, stretch=1)

        main_layout.addLayout(middle_layout)

        self.status_bar = QStatusBar()
        self.setStatusBar(self.status_bar)

        self.build_menu_bar()

    def build_menu_bar(self):
        """重建菜单栏：语言（23 项 + 跟随系统，带勾选）与关于。"""
        menubar = self.menuBar()
        menubar.clear()

        lang_menu = menubar.addMenu(TR('menu_lang'))
        self.lang_actions = {}

        act_auto = QAction(TR('menu_auto'), self)
        act_auto.setCheckable(True)
        act_auto.triggered.connect(lambda: self.apply_language('auto'))
        lang_menu.addAction(act_auto)
        self.lang_actions['auto'] = act_auto
        lang_menu.addSeparator()

        for tag in TAGS:
            act = QAction(LOCALES[tag]['name'], self)
            act.setCheckable(True)
            act.triggered.connect(lambda checked=False, t=tag: self.apply_language(t))
            lang_menu.addAction(act)
            self.lang_actions[tag] = act

        about_action = QAction(TR('menu_about'), self)
        about_action.triggered.connect(self.show_about)
        menubar.addAction(about_action)

    def apply_language(self, tag, save=True):
        if tag == 'auto':
            chosen = detect_system_lang() or 'zh-CN'
        else:
            chosen = normalize_tag(tag) or 'zh-CN'
        LANG.set(chosen)
        if save:
            save_lang(chosen)

        # RTL 由 Qt 内部布局引擎实现（无需原生 WS_EX_LAYOUTRTL）
        direction = Qt.RightToLeft if LANG.data.get('rtl') else Qt.LeftToRight
        QApplication.setLayoutDirection(direction)
        self.setLayoutDirection(direction)
        QApplication.setFont(app_font())

        self.setWindowTitle(TR('title'))
        self.build_menu_bar()
        for key, act in self.lang_actions.items():
            act.setChecked((key == 'auto' and tag == 'auto') or key == LANG.tag)

        self.lbl_dir.setText(TR('lbl_dir'))
        self.btn_browse.setText(TR('btn_browse'))
        self.btn_refresh.setText(TR('btn_refresh'))
        self.chk_system_files.setText(TR('chk_system_files'))
        self.btn_folder_options.setText(TR('btn_folder_options'))
        self.list_group.setTitle(TR('grp_file_list'))
        self.file_tree.setHeaderLabels([
            TR('hdr_name'), TR('hdr_size'), TR('hdr_type'),
            TR('hdr_attr'), TR('hdr_modified')])
        self.attr_group.setTitle(TR('grp_file_attr'))
        self.chk_readonly.setText(TR('chk_readonly'))
        self.chk_hidden.setText(TR('chk_hidden'))
        self.chk_system.setText(TR('chk_system'))
        self.chk_archive.setText(TR('chk_archive'))
        self.btn_apply.setText(TR('btn_apply'))
        self.btn_clear.setText(TR('btn_clear_selection'))
        self.lbl_quick.setText(TR('lbl_quick'))
        self.btn_hide.setText(TR('btn_hide'))
        self.btn_unhide.setText(TR('btn_unhide'))
        self.btn_readonly.setText(TR('btn_readonly'))
        self.btn_unreadonly.setText(TR('btn_unreadonly'))
        self.tip1.setText(TR('tip_double'))
        self.tip2.setText(TR('tip_system_red'))
        self.status_bar.showMessage(TR('status_ready'))
        self.load_directory()

    def show_about(self):
        dlg = AboutDialog(self)
        dlg.exec_()

    # ---- 功能逻辑 ---------------------------------------------------------
    def toggle_system_files(self, state):
        self.show_system_files = (state == Qt.Checked)
        self.load_directory()

    def browse_directory(self):
        directory = QFileDialog.getExistingDirectory(
            self, TR('dlg_dir_title'), self.current_directory)
        if directory:
            self.current_directory = directory
            self.dir_entry.setText(directory)
            self.load_directory()

    def load_directory(self):
        directory = self.dir_entry.text().strip()
        if not os.path.exists(directory):
            QMessageBox.critical(self, TR('err_title'),
                                 TF('err_dir_missing', directory))
            return

        self.current_directory = directory
        self.file_tree.clear()

        parent_dir = os.path.dirname(directory)
        if parent_dir and parent_dir != directory:
            item = QTreeWidgetItem(['..', '', TR('type_folder'), '', ''])
            item.setForeground(0, QBrush(QColor('blue')))
            self.file_tree.addTopLevelItem(item)

        try:
            items = list(Path(directory).iterdir())
            items.sort(key=lambda x: (not x.is_dir(), x.name.lower()))

            file_count = 0
            folder_count = 0
            system_file_count = 0

            for item_path in items:
                try:
                    file_stat = os.stat(item_path, follow_symlinks=False)
                    is_system = bool(file_stat.st_file_attributes &
                                     stat.FILE_ATTRIBUTE_SYSTEM)
                    is_hidden = bool(file_stat.st_file_attributes &
                                     stat.FILE_ATTRIBUTE_HIDDEN)

                    if not self.show_system_files and is_system:
                        continue

                    name = item_path.name
                    is_dir = item_path.is_dir()

                    if is_dir:
                        size_str = ''
                        file_type = TR('type_folder')
                        folder_count += 1
                    else:
                        size_str = self.format_size(file_stat.st_size)
                        file_type = item_path.suffix.upper() if item_path.suffix else TR('type_file')
                        file_count += 1

                    attrs = []
                    if file_stat.st_file_attributes & stat.FILE_ATTRIBUTE_READONLY:
                        attrs.append('R')
                    if file_stat.st_file_attributes & stat.FILE_ATTRIBUTE_HIDDEN:
                        attrs.append('H')
                    if is_system:
                        attrs.append('S')
                    if file_stat.st_file_attributes & stat.FILE_ATTRIBUTE_ARCHIVE:
                        attrs.append('A')
                    attr_str = ', '.join(attrs) if attrs else '-'

                    mod_time = datetime.fromtimestamp(file_stat.st_mtime).strftime(
                        '%Y-%m-%d %H:%M:%S')

                    tree_item = QTreeWidgetItem(
                        [name, size_str, file_type, attr_str, mod_time])

                    if is_system:
                        tree_item.setForeground(0, QBrush(QColor('red')))
                        system_file_count += 1
                    elif is_dir:
                        tree_item.setForeground(0, QBrush(QColor('blue')))

                    self.file_tree.addTopLevelItem(tree_item)
                except (PermissionError, OSError):
                    continue

            status_parts = [TF('status_counts', folder_count, file_count)]
            if self.show_system_files and system_file_count > 0:
                status_parts.append(TF('status_sys', system_file_count))
            status_parts.append(TF('status_current', directory))
            self.status_bar.showMessage(' | '.join(status_parts))
        except PermissionError:
            QMessageBox.critical(self, TR('err_perm_title'), TR('err_perm'))
        except Exception as e:
            QMessageBox.critical(self, TR('err_title'), TF('err_load', str(e)))

    def format_size(self, size):
        for unit in ('B', 'KB', 'MB', 'GB', 'TB'):
            if size < 1024.0:
                return '%.1f %s' % (size, unit)
            size /= 1024.0
        return '%.1f PB' % size

    def on_double_click(self, item, column):
        name = item.text(0)
        if name == '..':
            self.dir_entry.setText(os.path.dirname(self.current_directory))
            self.load_directory()
            return

        full_path = os.path.join(self.current_directory, name)
        if os.path.isdir(full_path):
            self.dir_entry.setText(full_path)
            self.load_directory()

    def on_selection_changed(self):
        selected_items = self.file_tree.selectedItems()
        if not selected_items:
            return

        item = selected_items[0]
        name = item.text(0)
        if name == '..':
            return

        full_path = os.path.join(self.current_directory, name)
        try:
            file_stat = os.stat(full_path, follow_symlinks=False)
            self.chk_readonly.setChecked(bool(
                file_stat.st_file_attributes & stat.FILE_ATTRIBUTE_READONLY))
            self.chk_hidden.setChecked(bool(
                file_stat.st_file_attributes & stat.FILE_ATTRIBUTE_HIDDEN))
            self.chk_system.setChecked(bool(
                file_stat.st_file_attributes & stat.FILE_ATTRIBUTE_SYSTEM))
            self.chk_archive.setChecked(bool(
                file_stat.st_file_attributes & stat.FILE_ATTRIBUTE_ARCHIVE))
        except (PermissionError, OSError) as e:
            QMessageBox.critical(self, TR('err_title'), TF('err_stat', str(e)))

    def apply_attributes(self):
        selected_items = self.file_tree.selectedItems()
        if not selected_items:
            QMessageBox.warning(self, TR('tip_title'), TR('err_no_select'))
            return

        reply = QMessageBox.question(
            self, TR('confirm_title'), TR('confirm_apply'),
            QMessageBox.Yes | QMessageBox.No)
        if reply == QMessageBox.No:
            return

        success_count = 0
        error_count = 0

        for item in selected_items:
            name = item.text(0)
            if name == '..':
                continue
            full_path = os.path.join(self.current_directory, name)
            try:
                file_stat = os.stat(full_path, follow_symlinks=False)
                new_attrs = file_stat.st_file_attributes

                if self.chk_readonly.isChecked():
                    new_attrs |= stat.FILE_ATTRIBUTE_READONLY
                else:
                    new_attrs &= ~stat.FILE_ATTRIBUTE_READONLY

                if self.chk_hidden.isChecked():
                    new_attrs |= stat.FILE_ATTRIBUTE_HIDDEN
                else:
                    new_attrs &= ~stat.FILE_ATTRIBUTE_HIDDEN

                if self.chk_system.isChecked():
                    new_attrs |= stat.FILE_ATTRIBUTE_SYSTEM
                else:
                    new_attrs &= ~stat.FILE_ATTRIBUTE_SYSTEM

                if self.chk_archive.isChecked():
                    new_attrs |= stat.FILE_ATTRIBUTE_ARCHIVE
                else:
                    new_attrs &= ~stat.FILE_ATTRIBUTE_ARCHIVE

                ctypes.windll.kernel32.SetFileAttributesW(full_path, new_attrs)
                success_count += 1
            except Exception:
                error_count += 1

        if success_count > 0:
            self.load_directory()

        if error_count > 0:
            QMessageBox.warning(self, TR('done_title'),
                                TF('result_mixed', success_count, error_count))
        else:
            QMessageBox.information(self, TR('success_title'),
                                    TF('result_ok', success_count))

    def quick_apply(self, action):
        selected_items = self.file_tree.selectedItems()
        if not selected_items:
            QMessageBox.warning(self, TR('tip_title'), TR('err_no_select'))
            return

        action_keys = {
            'hidden': 'act_hidden',
            'unhidden': 'act_unhidden',
            'readonly': 'act_readonly',
            'unreadonly': 'act_unreadonly',
        }
        action_name = TR(action_keys.get(action, 'act_hidden'))

        reply = QMessageBox.question(
            self, TR('confirm_title'), TF('confirm_quick', action_name),
            QMessageBox.Yes | QMessageBox.No)
        if reply == QMessageBox.No:
            return

        success_count = 0
        error_count = 0

        for item in selected_items:
            name = item.text(0)
            if name == '..':
                continue
            full_path = os.path.join(self.current_directory, name)
            try:
                file_stat = os.stat(full_path, follow_symlinks=False)
                current_attrs = file_stat.st_file_attributes

                if action == 'hidden':
                    new_attrs = current_attrs | stat.FILE_ATTRIBUTE_HIDDEN
                elif action == 'unhidden':
                    new_attrs = current_attrs & ~stat.FILE_ATTRIBUTE_HIDDEN
                elif action == 'readonly':
                    new_attrs = current_attrs | stat.FILE_ATTRIBUTE_READONLY
                elif action == 'unreadonly':
                    new_attrs = current_attrs & ~stat.FILE_ATTRIBUTE_READONLY
                else:
                    continue

                ctypes.windll.kernel32.SetFileAttributesW(full_path, new_attrs)
                success_count += 1
            except Exception:
                error_count += 1

        if success_count > 0:
            self.load_directory()

        if error_count > 0:
            QMessageBox.warning(
                self, TR('done_title'),
                TF('result_quick_mixed', action_name, success_count, error_count))
        else:
            QMessageBox.information(
                self, TR('success_title'),
                TF('result_quick_ok', action_name, success_count))

    def clear_selection(self):
        self.file_tree.clearSelection()
        self.chk_readonly.setChecked(False)
        self.chk_hidden.setChecked(False)
        self.chk_system.setChecked(False)
        self.chk_archive.setChecked(False)

    def open_folder_options(self):
        try:
            import subprocess
            subprocess.Popen([
                'explorer',
                'shell:::{6DFD7C5C-2451-11d3-A299-00C04F8EF1AF}',
            ])
        except Exception as e:
            QMessageBox.critical(self, TR('err_title'),
                                 TF('err_folder_opts', str(e)))


def main():
    if diagnostics():
        return 0
    init_lang()
    app = QApplication(sys.argv)
    app.setStyle('Fusion')
    app.setFont(app_font())
    app.setWindowIcon(QIcon(resource_path('fileattr_v2.ico')))
    window = FileAttrTool()
    window.show()
    return app.exec_()


if __name__ == '__main__':
    sys.exit(main())
