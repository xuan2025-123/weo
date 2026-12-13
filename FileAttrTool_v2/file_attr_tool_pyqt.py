"""
文件属性工具 v2.0 - PyQt5 版本
功能：查看和修改文件属性，支持显示/隐藏系统文件
"""
import os
import stat
import sys
from pathlib import Path
from datetime import datetime
import ctypes

from PyQt5.QtWidgets import (
    QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
    QLabel, QPushButton, QCheckBox, QTreeWidget, QTreeWidgetItem,
    QLineEdit, QGroupBox, QMessageBox, QFileDialog, QStatusBar,
)
from PyQt5.QtCore import Qt, pyqtSignal
from PyQt5.QtGui import QColor, QBrush, QIcon


def resource_path(relative_path):
    """获取资源绝对路径，兼容 PyInstaller 单文件模式。"""
    if getattr(sys, 'frozen', False) and hasattr(sys, '_MEIPASS'):
        base_path = sys._MEIPASS
    else:
        base_path = os.path.dirname(os.path.abspath(__file__))
    return os.path.join(base_path, relative_path)


class FileAttrTool(QMainWindow):
    def __init__(self):
        super().__init__()
        self.show_system_files = False
        self.current_directory = os.getcwd()
        self.init_ui()

    def init_ui(self):
        self.setWindowTitle('文件属性工具 v2.0')
        self.setGeometry(100, 100, 1100, 700)
        # 窗口左上角图标：Qt 窗口图标与 exe 文件图标是两条独立通道，必须显式设置
        self.setWindowIcon(QIcon(resource_path('fileattr_v2.ico')))

        central_widget = QWidget()
        self.setCentralWidget(central_widget)
        main_layout = QVBoxLayout(central_widget)

        toolbar_layout = QHBoxLayout()

        toolbar_layout.addWidget(QLabel('目录:'))
        self.dir_entry = QLineEdit(self.current_directory)
        self.dir_entry.returnPressed.connect(self.load_directory)
        toolbar_layout.addWidget(self.dir_entry)

        btn_browse = QPushButton('浏览')
        btn_browse.clicked.connect(self.browse_directory)
        toolbar_layout.addWidget(btn_browse)

        btn_refresh = QPushButton('刷新')
        btn_refresh.clicked.connect(self.load_directory)
        toolbar_layout.addWidget(btn_refresh)

        toolbar_layout.addSpacing(20)

        self.chk_system_files = QCheckBox('显示系统文件')
        self.chk_system_files.setChecked(False)
        self.chk_system_files.stateChanged.connect(self.toggle_system_files)
        toolbar_layout.addWidget(self.chk_system_files)

        toolbar_layout.addSpacing(20)

        btn_folder_options = QPushButton('打开文件夹选项')
        btn_folder_options.clicked.connect(self.open_folder_options)
        toolbar_layout.addWidget(btn_folder_options)

        toolbar_layout.addStretch()
        main_layout.addLayout(toolbar_layout)

        middle_layout = QHBoxLayout()

        list_group = QGroupBox('文件列表')
        list_layout = QVBoxLayout(list_group)
        self.file_tree = QTreeWidget()
        self.file_tree.setHeaderLabels(['文件名', '大小', '类型', '属性', '修改时间'])
        self.file_tree.setColumnWidth(0, 280)
        self.file_tree.setColumnWidth(1, 100)
        self.file_tree.setColumnWidth(2, 80)
        self.file_tree.setColumnWidth(3, 120)
        self.file_tree.setColumnWidth(4, 160)
        self.file_tree.itemDoubleClicked.connect(self.on_double_click)
        self.file_tree.itemSelectionChanged.connect(self.on_selection_changed)
        list_layout.addWidget(self.file_tree)
        middle_layout.addWidget(list_group, stretch=3)

        attr_group = QGroupBox('文件属性')
        attr_layout = QVBoxLayout(attr_group)
        self.chk_readonly = QCheckBox('只读 (R)')
        self.chk_hidden = QCheckBox('隐藏 (H)')
        self.chk_system = QCheckBox('系统 (S)')
        self.chk_archive = QCheckBox('存档 (A)')
        attr_layout.addWidget(self.chk_readonly)
        attr_layout.addWidget(self.chk_hidden)
        attr_layout.addWidget(self.chk_system)
        attr_layout.addWidget(self.chk_archive)
        attr_layout.addSpacing(20)

        btn_apply = QPushButton('应用属性')
        btn_apply.clicked.connect(self.apply_attributes)
        attr_layout.addWidget(btn_apply)

        btn_clear = QPushButton('取消选择')
        btn_clear.clicked.connect(self.clear_selection)
        attr_layout.addWidget(btn_clear)

        attr_layout.addSpacing(20)
        attr_layout.addWidget(QLabel('快捷操作:'))

        btn_hide = QPushButton('设为隐藏')
        btn_hide.clicked.connect(lambda: self.quick_apply('hidden'))
        attr_layout.addWidget(btn_hide)

        btn_unhide = QPushButton('取消隐藏')
        btn_unhide.clicked.connect(lambda: self.quick_apply('unhidden'))
        attr_layout.addWidget(btn_unhide)

        btn_readonly = QPushButton('设为只读')
        btn_readonly.clicked.connect(lambda: self.quick_apply('readonly'))
        attr_layout.addWidget(btn_readonly)

        btn_unreadonly = QPushButton('取消只读')
        btn_unreadonly.clicked.connect(lambda: self.quick_apply('unreadonly'))
        attr_layout.addWidget(btn_unreadonly)

        attr_layout.addSpacing(20)

        label_tip1 = QLabel('提示：双击文件夹进入')
        label_tip1.setStyleSheet('color: gray;')
        attr_layout.addWidget(label_tip1)

        label_tip2 = QLabel('系统文件以红色显示')
        label_tip2.setStyleSheet('color: red;')
        attr_layout.addWidget(label_tip2)

        attr_layout.addStretch()
        middle_layout.addWidget(attr_group, stretch=1)

        main_layout.addLayout(middle_layout)

        self.status_bar = QStatusBar()
        self.setStatusBar(self.status_bar)
        self.status_bar.showMessage('就绪')

        self.load_directory()

    def toggle_system_files(self, state):
        self.show_system_files = (state == Qt.Checked)
        self.load_directory()

    def browse_directory(self):
        directory = QFileDialog.getExistingDirectory(
            self, '选择目录', self.current_directory)
        if directory:
            self.current_directory = directory
            self.dir_entry.setText(directory)
            self.load_directory()

    def load_directory(self):
        directory = self.dir_entry.text().strip()
        if not os.path.exists(directory):
            QMessageBox.critical(self, '错误', f'目录不存在: {directory}')
            return

        self.current_directory = directory
        self.file_tree.clear()

        parent_dir = os.path.dirname(directory)
        if parent_dir and parent_dir != directory:
            item = QTreeWidgetItem(['..', '', '文件夹', '', ''])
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
                        file_type = '文件夹'
                        folder_count += 1
                    else:
                        size_str = self.format_size(file_stat.st_size)
                        file_type = item_path.suffix.upper() if item_path.suffix else '文件'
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

            status_parts = [f'{folder_count} 个文件夹, {file_count} 个文件']
            if self.show_system_files and system_file_count > 0:
                status_parts.append(f'{system_file_count} 个系统文件')
            status_parts.append(f'当前: {directory}')
            self.status_bar.showMessage(' | '.join(status_parts))
        except PermissionError:
            QMessageBox.critical(self, '权限错误', '没有权限访问该目录')
        except Exception as e:
            QMessageBox.critical(self, '错误', f'加载目录时出错: {str(e)}')

    def format_size(self, size):
        for unit in ('B', 'KB', 'MB', 'GB', 'TB'):
            if size < 1024.0:
                return f'{size:.1f} {unit}'
            size /= 1024.0
        return f'{size:.1f} PB'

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
            QMessageBox.critical(self, '错误', f'无法读取文件属性: {str(e)}')

    def apply_attributes(self):
        selected_items = self.file_tree.selectedItems()
        if not selected_items:
            QMessageBox.warning(self, '提示', '请先选择文件')
            return

        reply = QMessageBox.question(
            self, '确认', '确定要修改所选文件的属性吗？',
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
                new_attrs = current_attrs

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
            except Exception as e:
                error_count += 1

        if success_count > 0:
            self.load_directory()

        if error_count > 0:
            QMessageBox.warning(
                self, '完成',
                f'成功修改 {success_count} 个文件\n失败 {error_count} 个文件')
        else:
            QMessageBox.information(
                self, '成功', f'已成功修改 {success_count} 个文件的属性')

    def quick_apply(self, action):
        selected_items = self.file_tree.selectedItems()
        if not selected_items:
            QMessageBox.warning(self, '提示', '请先选择文件')
            return

        action_names = {
            'hidden': '隐藏',
            'unhidden': '取消隐藏',
            'readonly': '设为只读',
            'unreadonly': '取消只读',
        }
        action_name = action_names.get(action, action)

        reply = QMessageBox.question(
            self, '确认', f'确定要将所选文件{action_name}吗？',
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
            except Exception as e:
                error_count += 1

        if success_count > 0:
            self.load_directory()

        if error_count > 0:
            QMessageBox.warning(
                self, '完成',
                f'成功{action_name} {success_count} 个文件\n失败 {error_count} 个文件')
        else:
            QMessageBox.information(
                self, '成功', f'已成功{action_name} {success_count} 个文件')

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
            QMessageBox.critical(self, '错误', f'无法打开文件夹选项: {str(e)}')


def main():
    app = QApplication(sys.argv)
    app.setStyle('Fusion')
    app.setWindowIcon(QIcon(resource_path('fileattr_v2.ico')))
    window = FileAttrTool()
    window.show()
    sys.exit(app.exec_())


if __name__ == '__main__':
    main()
