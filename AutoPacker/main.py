# -*- coding: utf-8 -*-
"""
AutoPacker - 自动 ZIP 打包工具
================================
功能：
  1. 开机自启动（写入注册表 HKCU\\...\\Run）
  2. 定时打包（指定 年/月/日/时/分/秒 触发，可选每天重复）
  3. 倒计时打包（时/分/秒 倒计时结束后触发）
  4. 用户自选源文件夹、ZIP 保存目标文件夹
  5. 经 PyInstaller 打包为独立 EXE，无需任何运行环境

命令行参数：
  --auto      由开机自启动拉起时使用（自动恢复上次已启动的任务）
  --selftest  无界面自测核心逻辑（打包 / 配置 / 注册表）
  --lang=TAG  指定 BCP 47 语言标签（如 zh-CN / ar-SA），覆盖配置与系统语言
  --list-langs 列出全部支持的语言

源码解析自 AutoPacker.exe（PyInstaller / Python 3.13），功能等价重写并加入多语言支持。
作者: Xuanhhx
仓库: https://github.com/xuanhhx/autopacker
"""

import argparse
import json
import os
import sys
import threading
import time
import zipfile
from datetime import datetime

APP_NAME = 'AutoPacker'
APP_DISPLAY_ZH = 'AutoPacker 自动打包工具'
APP_AUTHOR = 'Xuanhhx'
APP_REPO = 'https://github.com/xuanhhx/autopacker'
CONFIG_VERSION = 1

# ---------------------------------------------------------------- 本地化 ----
from locales import LOCALES, BY_TAG, TAGS, LCID_MAP, FALLBACK

_LOC = LOCALES[0]
_RTL = False
_LANG_TAG = 'zh-CN'


def _system_tag():
    """按 Windows 系统 UI 语言推断 BCP 47 标签。"""
    try:
        import ctypes
        lcid = ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0xFFFF
        tag = LCID_MAP.get(lcid)
        if tag:
            return tag
        # 取主语言部分做回退
        import locale as _locmod
        name = _locmod.getdefaultlocale()[0] or ''
        name = name.replace('_', '-')
    except Exception:
        name = ''
    if not name:
        return 'zh-CN'
    if name in BY_TAG:
        return name
    if name in FALLBACK:
        return FALLBACK[name]
    prefix = name.split('-')[0].lower()
    for t in TAGS:
        if t.split('-')[0].lower() == prefix:
            return t
    return 'zh-CN'


def resolve_tag(tag):
    """把任意 BCP 47 标签/别名归一到支持的语言标签。"""
    if not tag:
        return None
    tag = tag.strip().replace('_', '-')
    if tag in BY_TAG:
        return tag
    if tag.lower() in FALLBACK:
        return FALLBACK[tag.lower()]
    prefix = tag.split('-')[0].lower()
    for t in TAGS:
        if t.lower() == prefix:
            return t
    for t in TAGS:
        if t.split('-')[0].lower() == prefix:
            return t
    return None


def set_language(tag):
    """切换当前语言，返回实际生效的标签。"""
    global _LOC, _RTL, _LANG_TAG, APP_DISPLAY
    real = resolve_tag(tag) or 'zh-CN'
    _LANG_TAG = real
    _LOC = BY_TAG[real]
    _RTL = bool(_LOC['rtl'])
    APP_DISPLAY = _LOC['title']
    return real


def L(key):
    """取当前语言的字符串。"""
    return _LOC.get(key, LOCALES[0].get(key, key))


def APP_DISPLAY():
    return _LOC['title']


def app_dir():
    """EXE 所在目录（或源码目录）。"""
    if getattr(sys, 'frozen', False):
        return os.path.dirname(os.path.abspath(sys.executable))
    return os.path.dirname(os.path.abspath(__file__))


def config_path():
    base = os.environ.get('APPDATA') or app_dir()
    d = os.path.join(base, APP_NAME)
    os.makedirs(d, exist_ok=True)
    return os.path.join(d, 'config.json')


DEFAULT_CONFIG = {
    'version': CONFIG_VERSION,
    'source_dir': '',
    'source_is_file': False,  # False=源为文件夹，True=源为单个文件
    'dest_dir': '',
    'mode': 'timed',
    'timed': {'year': 2026, 'month': 1, 'day': 1, 'hour': 0, 'minute': 0,
              'second': 0, 'repeat_daily': False},
    'countdown': {'hours': 1, 'minutes': 0, 'seconds': 0},
    'autostart': False,
    'task_active': False,
    'next_run': None,
    'language': '',  # 空 = 跟随系统
}


def load_config():
    cfg = json.loads(json.dumps(DEFAULT_CONFIG))
    try:
        with open(config_path(), 'r', encoding='utf-8') as f:
            data = json.load(f)
        for k, v in data.items():
            if isinstance(v, dict) and isinstance(cfg.get(k), dict):
                cfg[k].update(v)
            else:
                cfg[k] = v
    except (OSError, ValueError):
        pass
    return cfg


def save_config(cfg):
    try:
        with open(config_path(), 'w', encoding='utf-8') as f:
            json.dump(cfg, f, ensure_ascii=False, indent=2)
    except OSError:
        pass


def set_autostart(enable):
    """写入/删除注册表 Run 键，实现开机自启动。"""
    import winreg
    key_path = 'Software\\Microsoft\\Windows\\CurrentVersion\\Run'
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, key_path, 0,
                        winreg.KEY_SET_VALUE) as key:
        try:
            if enable:
                if getattr(sys, 'frozen', False):
                    cmd = '"{}" --auto'.format(sys.executable)
                else:
                    cmd = '"{}" "{}" --auto'.format(
                        sys.executable, os.path.abspath(__file__))
                winreg.SetValueEx(key, APP_NAME, 0, winreg.REG_SZ, cmd)
            else:
                try:
                    winreg.DeleteValue(key, APP_NAME)
                except FileNotFoundError:
                    pass
        finally:
            pass


def get_autostart():
    import winreg
    try:
        with winreg.OpenKey(
                winreg.HKEY_CURRENT_USER,
                'Software\\Microsoft\\Windows\\CurrentVersion\\Run') as key:
            val, _ = winreg.QueryValueEx(key, APP_NAME)
            return '--auto' in val
    except FileNotFoundError:
        return False
    except OSError:
        return False


def is_leap_year(year):
    """闰年：能被 4 整除但不能被 100 整除，或能被 400 整除。"""
    return year % 4 == 0 and year % 100 != 0 or year % 400 == 0


def days_in_month(year, month):
    if month == 2:
        return 29 if is_leap_year(year) else 28
    if month in (4, 6, 9, 11):
        return 30
    return 31


def make_zip(source_dir, dest_dir, log=print, progress=None):
    """把源打包为 dest_dir/<源名>_<时间戳>.zip，返回输出路径。
    源可以是文件夹（保留 base/相对路径 结构）或单个文件（直接放 ZIP 根目录）。
    """
    source = os.path.abspath(source_dir)
    is_file = os.path.isfile(source)
    if not is_file and not os.path.isdir(source):
        raise ValueError(L('err_src_missing') + source)
    if not dest_dir:
        raise ValueError(L('err_dst_not_set'))
    os.makedirs(dest_dir, exist_ok=True)
    base = os.path.basename(source.rstrip('\\/')) or ('backup' if not is_file
                                                      else 'file')
    if is_file:
        base = os.path.splitext(base)[0] or 'file'
    stamp = datetime.now().strftime('%Y%m%d_%H%M%S')
    out = os.path.join(dest_dir, '{}_{}.zip'.format(base, stamp))
    out_abs = os.path.abspath(out)
    count = 0
    total_size = 0

    def _add(zf, full, arc):
        """写入单个文件，返回是否成功。"""
        if os.path.abspath(full) == out_abs:
            return False
        try:
            zf.write(full, arcname=arc)
        except (OSError, PermissionError) as e:
            log(L('log_skip_file') + '{} ({})'.format(full, e))
            return False
        return os.path.getsize(full)

    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        if is_file:
            # 单文件：直接放到 ZIP 根目录，保留原文件名
            size = _add(zf, source, os.path.basename(source))
            if size is False:
                raise ValueError(L('err_src_missing') + source)
            count = 1
            total_size = size
            if progress:
                progress(count)
        else:
            for root, dirs, files in os.walk(source):
                dirs.sort()
                for name in sorted(files):
                    full = os.path.join(root, name)
                    arc = os.path.join(base, os.path.relpath(full, source))
                    size = _add(zf, full, arc)
                    if size is False:
                        continue
                    count += 1
                    total_size += size
                    if progress:
                        progress(count)
    log(L('log_done') % out)
    log(L('log_stats') % (count, total_size / 1048576,
                          os.path.getsize(out) / 1048576))
    return out


class Scheduler:
    """后台线程：到点触发回调；定时模式可选每天重复。"""

    def __init__(self, on_trigger):
        self.on_trigger = on_trigger
        self.next_run = None
        self.repeat_daily = False
        self._stop = threading.Event()
        self._thread = None

    @property
    def running(self):
        return self._thread is not None and self._thread.is_alive()

    def start(self, next_run_ts, repeat_daily=False):
        self.stop()
        self._stop.clear()
        self.next_run = next_run_ts
        self.repeat_daily = repeat_daily
        self._thread = threading.Thread(target=self._loop, daemon=True)
        self._thread.start()

    def stop(self):
        self._stop.set()
        if self._thread and self._thread.is_alive():
            self._thread.join(timeout=2)
        self._thread = None

    def _loop(self):
        while not self._stop.is_set():
            try:
                if self.next_run and time.time() >= self.next_run:
                    self.on_trigger()
                    if self.repeat_daily:
                        while self.next_run and self.next_run <= time.time():
                            self.next_run += 86400
                    else:
                        return
                self._stop.wait(0.5)
            except Exception:
                if self.repeat_daily and self.next_run:
                    while self.next_run and self.next_run <= time.time():
                        self.next_run += 86400
                else:
                    return


def selftest():
    import shutil
    import tempfile
    if sys.stdout is None:
        sys.stdout = open(os.path.join(app_dir(), 'autopacker_selftest.log'),
                          'w', encoding='utf-8', buffering=1)
        sys.stderr = sys.stdout
    print('[1/5] 测试 ZIP 打包逻辑 ...')
    tmp = tempfile.mkdtemp(prefix='autopacker_test_')
    try:
        src = os.path.join(tmp, 'src')
        dst = os.path.join(tmp, 'dst')
        os.makedirs(os.path.join(src, 'sub'))
        with open(os.path.join(src, 'a.txt'), 'w', encoding='utf-8') as f:
            f.write('hello' * 300)
        with open(os.path.join(src, 'sub', 'b.txt'), 'w', encoding='utf-8') as f:
            f.write('world' * 300)
        out = make_zip(src, dst, log=lambda m: None)
        with zipfile.ZipFile(out) as zf:
            names = zf.namelist()
            a = [n for n in names if n.endswith('a.txt')]
            b = [n for n in names if n.endswith('b.txt')]
            assert a and b, names
            assert zf.read(a[0]).startswith(b'hello')
        print('    ZIP 校验通过:', os.path.basename(out))

        # 单文件打包：源为单个文件，ZIP 内应直接含该文件（根目录，无子目录）
        single = os.path.join(tmp, 'report.txt')
        with open(single, 'w', encoding='utf-8') as f:
            f.write('single-file-content' * 50)
        out2 = make_zip(single, dst, log=lambda m: None)
        with zipfile.ZipFile(out2) as zf:
            names2 = zf.namelist()
            assert names2 == ['report.txt'], names2
            assert zf.read('report.txt').startswith(b'single-file-content')
        print('    单文件 ZIP 校验通过:', os.path.basename(out2))

        print('[2/5] 测试配置读写 ...')
        cfg = load_config()
        cfg['source_dir'] = src
        save_config(cfg)
        assert load_config()['source_dir'] == src
        print('    配置读写通过:', config_path())

        print('[3/5] 测试注册表开机自启设置 ...')
        set_autostart(True)
        assert get_autostart(), '自启注册失败'
        set_autostart(False)
        assert not get_autostart(), '自启删除失败'
        print('    注册表自启设置/移除通过')

        print('[4/5] 测试调度器 ...')
        fired = threading.Event()
        sch = Scheduler(on_trigger=lambda: fired.set())
        sch.start(time.time() + 1.2)
        assert fired.wait(timeout=5), '调度器未在预期时间触发'
        sch.stop()
        print('    调度器触发通过')

        print('[5/5] 测试日历日期校验（闰年 / 大小月） ...')
        assert is_leap_year(2000), '2000 应为闰年（能被400整除）'
        assert not is_leap_year(1900), '1900 应为平年（能被100但不能被400整除）'
        assert is_leap_year(2024), '2024 应为闰年（能被4整除）'
        assert not is_leap_year(2026), '2026 应为平年'
        assert not is_leap_year(2100), '2100 应为平年（能被100整除）'
        for m in (1, 3, 5, 7, 8, 10, 12):
            assert days_in_month(2026, m) == 31
        for m in (4, 6, 9, 11):
            assert days_in_month(2026, m) == 30
        assert days_in_month(2024, 2) == 29
        assert days_in_month(2026, 2) == 28
        import calendar
        for yy in range(2000, 2101):
            for mth in range(1, 13):
                assert days_in_month(yy, mth) == calendar.monthrange(yy, mth)[1]
        print('    闰年判断与大小月天数全部通过（2000-2100 全量对照 OK）')
        shutil.rmtree(tmp, ignore_errors=True)
        print('SELFTEST OK')
        return 0
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def _icon_path():
    """定位 autopacker.ico：PyInstaller _MEIPASS 优先，其次源码/EXE 目录。"""
    roots = []
    mp = getattr(sys, '_MEIPASS', None)
    if mp:
        roots.append(mp)
    roots.append(os.path.dirname(os.path.abspath(__file__)))
    if getattr(sys, 'frozen', False):
        roots.append(os.path.dirname(sys.executable))
    for base in roots:
        p = os.path.join(base, 'autopacker.ico')
        if os.path.exists(p):
            return p
    return None


def _set_window_icon(hwnd):
    """给窗口设置自定义图标。
    tkinter 在 Windows 上用 IDI_APPLICATION 注册窗口类，不读 EXE 图标，
    因此标题栏/任务栏默认显示系统图标。这里用 LoadImageW 加载 ICO，
    再以 WM_SETICON 同时设置 ICON_SMALL / ICON_BIG（含 64 位句柄类型声明）。
    """
    path = _icon_path()
    if not path or not hwnd:
        return
    try:
        import ctypes
        from ctypes import wintypes
        u = ctypes.windll.user32
        IMAGE_ICON = 1
        LR_LOADFROMFILE = 0x0010
        LR_DEFAULTSIZE = 0x0040
        u.LoadImageW.argtypes = [wintypes.HINSTANCE, wintypes.LPCWSTR,
                                 wintypes.UINT, ctypes.c_int, ctypes.c_int,
                                 wintypes.UINT]
        u.LoadImageW.restype = wintypes.HICON
        hicon = u.LoadImageW(None, path, IMAGE_ICON, 0, 0,
                             LR_LOADFROMFILE | LR_DEFAULTSIZE)
        if not hicon:
            return
        WM_SETICON = 0x0080
        ICON_SMALL, ICON_BIG = 0, 1
        u.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT,
                                   wintypes.WPARAM, wintypes.LPARAM]
        u.SendMessageW.restype = ctypes.c_ssize_t
        u.SendMessageW(hwnd, WM_SETICON, ICON_SMALL, int(hicon))
        u.SendMessageW(hwnd, WM_SETICON, ICON_BIG, int(hicon))
    except Exception:
        pass


def _apply_rtl(hwnd):
    """给顶层窗口设置 WS_EX_LAYOUTRTL，实现整窗 RTL 镜像。"""
    if not _RTL:
        return
    try:
        import ctypes
        from ctypes import wintypes
        GWL_EXSTYLE = -20
        WS_EX_LAYOUTRTL = 0x00400000
        u = ctypes.windll.user32
        u.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
        u.GetWindowLongW.restype = ctypes.c_long
        u.SetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_long]
        u.SetWindowLongW.restype = ctypes.c_long
        h = wintypes.HWND(hwnd)
        style = u.GetWindowLongW(h, GWL_EXSTYLE)
        u.SetWindowLongW(h, GWL_EXSTYLE, style | WS_EX_LAYOUTRTL)
    except Exception:
        pass


def run_gui(auto=False):
    import queue
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    cfg = load_config()
    cfg['language'] = _LANG_TAG
    save_config(cfg)
    log_q = queue.Queue()
    root = tk.Tk()
    root.title(L('title'))
    root.geometry('640x620')
    root.minsize(600, 560)
    try:
        _h = int(root.frame(), 16)
        _apply_rtl(_h)
    except Exception:
        pass

    def _deferred_icon():
        """窗口映射后再设图标：Tk 创建 HWND 时会重置图标，过早设置会被覆盖。"""
        try:
            _set_window_icon(int(root.frame(), 16))
        except Exception:
            pass
    root.after(0, _deferred_icon)
    root.after(400, _deferred_icon)  # 保险：部分主题下映射较晚

    def log(msg):
        log_q.put('[{}] {}'.format(datetime.now().strftime('%H:%M:%S'), msg))

    def flush_log():
        try:
            while True:
                line = log_q.get_nowait()
                log_text.configure(state='normal')
                log_text.insert('end', line + '\n')
                log_text.see('end')
                log_text.configure(state='disabled')
        except queue.Empty:
            pass
        root.after(200, flush_log)

    def do_backup():
        src = source_var.get().strip()
        dst = dest_var.get().strip()

        def work():
            try:
                log(L('log_start') + src)
                make_zip(src, dst, log=log)
            except Exception as e:
                log(L('log_fail_prefix') + str(e))
                root.after(0, lambda: messagebox.showerror(
                    L('title'), str(e)))

        threading.Thread(target=work, daemon=True).start()

    # 调度器先用占位回调，on_trigger 定义后再绑定
    scheduler = Scheduler(on_trigger=lambda: root.after(0, lambda: None))

    def on_trigger():
        log(L('log_trigger'))
        do_backup()
        if scheduler.repeat_daily:
            nxt = datetime.fromtimestamp(scheduler.next_run)
            log(L('log_repeat_next') % nxt.strftime('%Y-%m-%d %H:%M:%S'))
            return
        cfg['task_active'] = False
        save_config(cfg)
        set_status(L('log_finished'))
        start_btn.state(['!disabled'])
        stop_btn.state(['disabled'])

    scheduler.on_trigger = lambda: root.after(0, on_trigger)

    def set_status(text):
        status_var.set(text)

    def start_task(from_autostart=False):
        src = source_var.get().strip()
        dst = dest_var.get().strip()
        is_file = bool(src_type_var.get())
        src_ok = os.path.isfile(src) if is_file else os.path.isdir(src)
        if not src_ok:
            if not from_autostart:
                key = 'err_src_invalid_file' if is_file else 'err_src_invalid'
                messagebox.showwarning(L('title'), L(key))
            return
        if not dst:
            if not from_autostart:
                messagebox.showwarning(L('title'), L('err_dst_empty'))
            return
        mode = mode_var.get()
        now = time.time()
        try:
            if mode == 'timed':
                try:
                    y = int(year_var.get())
                    mo = int(month_var.get())
                    d = int(day_var.get())
                    hh = int(hour_var.get())
                    mi = int(minute_var.get())
                    ss = int(second_var.get())
                except (ValueError, TypeError):
                    if not from_autostart:
                        messagebox.showwarning(L('title'), L('err_time_invalid'))
                    return
                if not (1 <= mo <= 12):
                    if not from_autostart:
                        messagebox.showwarning(L('title'), L('err_month'))
                    return
                dim = days_in_month(y, mo)
                if not (1 <= d <= dim):
                    if not from_autostart:
                        messagebox.showwarning(L('title'), L('err_day_range') % (y, mo, dim, dim))
                    return
                try:
                    dt = datetime(y, mo, d, hh, mi, ss)
                    ts = dt.timestamp()
                except ValueError:
                    if not from_autostart:
                        messagebox.showwarning(L('title'), L('err_time_range'))
                    return
                repeat = bool(repeat_var.get())
                if repeat:
                    while ts <= now:
                        ts += 86400
                elif ts <= now:
                    if not from_autostart:
                        messagebox.showwarning(L('title'), L('err_time_past'))
                    return
            else:
                try:
                    secs = (int(cd_h_var.get() or 0) * 3600
                            + int(cd_m_var.get() or 0) * 60
                            + int(cd_s_var.get() or 0))
                except (ValueError, TypeError):
                    secs = 0
                if secs <= 0:
                    if not from_autostart:
                        messagebox.showwarning(L('title'), L('err_cd_zero'))
                    return
                ts = now + secs
                repeat = False
        except (ValueError, TypeError):
            if not from_autostart:
                messagebox.showwarning(L('title'), L('err_time_invalid'))
            return

        scheduler.start(ts, repeat_daily=repeat)
        cfg.update(source_dir=src, source_is_file=is_file, dest_dir=dst,
                   mode=mode, task_active=True,
                   next_run=ts if mode == 'timed' else None)
        cfg['timed'].update(
            year=int(year_var.get()), month=int(month_var.get()),
            day=int(day_var.get()), hour=int(hour_var.get()),
            minute=int(minute_var.get()), second=int(second_var.get()),
            repeat_daily=bool(repeat_var.get()))
        cfg['countdown'].update(
            hours=int(cd_h_var.get() or 0), minutes=int(cd_m_var.get() or 0),
            seconds=int(cd_s_var.get() or 0))
        save_config(cfg)
        start_btn.state(['disabled'])
        stop_btn.state(['!disabled'])
        log(L('log_task_started') % datetime.fromtimestamp(ts).strftime('%Y-%m-%d %H:%M:%S'))

    def stop_task():
        scheduler.stop()
        cfg['task_active'] = False
        save_config(cfg)
        start_btn.state(['!disabled'])
        stop_btn.state(['disabled'])
        set_status(L('log_stopped'))
        log(L('log_stopped_manual'))

    pad = {'padx': 8, 'pady': 4}

    frm_paths = ttk.LabelFrame(root, text=L('grp_paths'))
    frm_paths.pack(fill='x', **pad)
    source_var = tk.StringVar(value=cfg['source_dir'])
    dest_var = tk.StringVar(value=cfg['dest_dir'])
    src_type_var = tk.BooleanVar(value=bool(cfg.get('source_is_file', False)))

    # 源类型切换：文件夹 / 单个文件
    ttk.Label(frm_paths, text=L('src_type_label')).grid(
        row=0, column=0, sticky='e', padx=6, pady=(6, 2))
    type_frame = ttk.Frame(frm_paths)
    type_frame.grid(row=0, column=1, columnspan=2, sticky='w', padx=4, pady=(6, 2))

    src_label = ttk.Label(frm_paths)
    src_label.grid(row=1, column=0, sticky='e', padx=6, pady=6)
    ttk.Entry(frm_paths, textvariable=source_var, width=52).grid(
        row=1, column=1, padx=4)

    def _on_src_type(clear=True):
        """切换源类型时更新标签；clear=True 时清空旧路径避免文件/文件夹串用。"""
        src_label.configure(text=L('lbl_src_file') if src_type_var.get()
                            else L('lbl_src'))
        if clear:
            source_var.set('')

    def _browse_source():
        if src_type_var.get():
            picked = filedialog.askopenfilename()
        else:
            picked = filedialog.askdirectory()
        if picked:
            source_var.set(picked)

    ttk.Radiobutton(type_frame, text=L('src_type_folder'), variable=src_type_var,
                    value=False, command=_on_src_type).pack(side='left')
    ttk.Radiobutton(type_frame, text=L('src_type_file'), variable=src_type_var,
                    value=True, command=_on_src_type).pack(side='left', padx=(16, 0))
    ttk.Button(frm_paths, text=L('browse'), command=_browse_source).grid(
        row=1, column=2, padx=6)

    _on_src_type(clear=False)  # 初始化标签，保留从配置加载的路径

    ttk.Label(frm_paths, text=L('lbl_dst')).grid(
        row=2, column=0, sticky='e', padx=6, pady=6)
    ttk.Entry(frm_paths, textvariable=dest_var, width=52).grid(
        row=2, column=1, padx=4)
    ttk.Button(frm_paths, text=L('browse'), command=lambda: dest_var.set(
        filedialog.askdirectory() or dest_var.get())).grid(
        row=2, column=2, padx=6)

    frm_mode = ttk.LabelFrame(root, text=L('grp_mode'))
    frm_mode.pack(fill='x', **pad)
    mode_var = tk.StringVar(value=cfg['mode'])
    t = cfg['timed']
    now_dt = datetime.now()
    rb1 = ttk.Radiobutton(frm_mode, text=L('rb_timed'), variable=mode_var,
                          value='timed')
    rb1.grid(row=0, column=0, columnspan=12, sticky='w', padx=6, pady=(6, 0))

    def spin(parent, var, frm_, to, width=6):
        return ttk.Spinbox(parent, textvariable=var, from_=frm_, to=to,
                           width=width)

    year_var = tk.StringVar(value=str(t['year'] if t['year'] > 2000 else now_dt.year))
    month_var = tk.StringVar(value=str(t['month']))
    day_var = tk.StringVar(value=str(t['day']))
    hour_var = tk.StringVar(value=str(t['hour']))
    minute_var = tk.StringVar(value=str(t['minute']))
    second_var = tk.StringVar(value=str(t['second']))
    row1 = [
        (L('lbl_y'), year_var, 2020, 2100, 7),
        (L('lbl_mo'), month_var, 1, 12, 4),
        (L('lbl_d'), day_var, 1, 31, 4),
        (L('lbl_h'), hour_var, 0, 23, 4),
        (L('lbl_mi'), minute_var, 0, 59, 4),
        (L('lbl_s'), second_var, 0, 59, 4),
    ]
    spins = {}
    col = 0
    for label, var, a, b, w in row1:
        sb = spin(frm_mode, var, a, b, w)
        sb.grid(row=1, column=col, padx=(8, 0), pady=4)
        spins[label] = sb
        ttk.Label(frm_mode, text=label).grid(
            row=1, column=col + 1, padx=(2, 4))
        col += 2

    def update_day_limit(*_):
        try:
            y = int(year_var.get())
            mo = min(max(int(month_var.get()), 1), 12)
            limit = days_in_month(y, mo)
            spins[L('lbl_d')].configure(to=limit)
            d = int(day_var.get())
            if d > limit:
                day_var.set(str(limit))
                log(L('log_day_adjust') % (y, mo, limit, limit))
        except (ValueError, TypeError):
            pass

    year_var.trace_add('write', update_day_limit)
    month_var.trace_add('write', update_day_limit)
    spins[L('lbl_d')].bind('<FocusOut>', update_day_limit)
    update_day_limit()

    repeat_var = tk.BooleanVar(value=bool(t['repeat_daily']))
    ttk.Checkbutton(frm_mode, text=L('ck_repeat'), variable=repeat_var).grid(
        row=2, column=0, columnspan=12, sticky='w', padx=(14, 6), pady=(0, 6))

    rb2 = ttk.Radiobutton(frm_mode, text=L('rb_countdown'), variable=mode_var,
                          value='countdown')
    rb2.grid(row=3, column=0, columnspan=12, sticky='w', padx=6, pady=(8, 0))

    c = cfg['countdown']
    cd_h_var = tk.StringVar(value=str(c['hours']))
    cd_m_var = tk.StringVar(value=str(c['minutes']))
    cd_s_var = tk.StringVar(value=str(c['seconds']))
    row2 = [
        (L('lbl_cd_h'), cd_h_var, 0, 999, 5),
        (L('lbl_cd_m'), cd_m_var, 0, 59, 4),
        (L('lbl_cd_s'), cd_s_var, 0, 59, 4),
    ]
    col = 0
    for label, var, a, b, w in row2:
        spin(frm_mode, var, a, b, w).grid(
            row=4, column=col, padx=(8, 0), pady=(4, 8))
        ttk.Label(frm_mode, text=label).grid(
            row=4, column=col + 1, padx=(2, 10))
        col += 2

    frm_run = ttk.LabelFrame(root, text=L('grp_run'))
    frm_run.pack(fill='x', **pad)
    autostart_var = tk.BooleanVar(value=bool(cfg['autostart']))

    def on_autostart_toggle():
        try:
            set_autostart(bool(autostart_var.get()))
            cfg['autostart'] = bool(autostart_var.get())
            save_config(cfg)
            log(L('log_autostart_on') if autostart_var.get()
                else L('log_autostart_off'))
        except OSError as e:
            messagebox.showerror(L('title'), L('log_reg_fail') % e)

    ttk.Checkbutton(frm_run, text=L('ck_autostart'), variable=autostart_var,
                    command=on_autostart_toggle).grid(
        row=0, column=0, columnspan=4, sticky='w', padx=6, pady=6)
    start_btn = ttk.Button(frm_run, text=L('btn_start'), command=start_task)
    start_btn.grid(row=1, column=0, padx=8, pady=(0, 8))
    stop_btn = ttk.Button(frm_run, text=L('btn_stop'), command=stop_task)
    stop_btn.grid(row=1, column=1, padx=8, pady=(0, 8))
    stop_btn.state(['disabled'])
    ttk.Button(frm_run, text=L('btn_now'), command=do_backup).grid(
        row=1, column=2, padx=8, pady=(0, 8))
    status_var = tk.StringVar(value=L('st_ready'))
    ttk.Label(frm_run, textvariable=status_var, foreground='#0a6').grid(
        row=2, column=0, columnspan=4, sticky='w', padx=8, pady=(0, 6))

    frm_log = ttk.LabelFrame(root, text=L('grp_log'))
    frm_log.pack(fill='both', expand=True, **pad)
    log_text = tk.Text(frm_log, height=10, state='disabled', wrap='none')
    scroll = ttk.Scrollbar(frm_log, command=log_text.yview)
    log_text.configure(yscrollcommand=scroll.set)
    log_text.pack(side='left', fill='both', expand=True)
    scroll.pack(side='right', fill='y')

    def refresh_status():
        if scheduler.running and scheduler.next_run:
            remain = max(0, int(scheduler.next_run - time.time()))
            h, rem = divmod(remain, 3600)
            m, s = divmod(rem, 60)
            set_status(L('st_running') % (
                h, m, s,
                datetime.fromtimestamp(scheduler.next_run).strftime('%Y-%m-%d %H:%M:%S')))
            root.after(500, refresh_status)

    def on_close():
        if scheduler.running:
            if not messagebox.askyesno(L('title'), L('confirm_close')):
                return
        scheduler.stop()
        cfg.update(source_dir=source_var.get().strip(),
                   source_is_file=bool(src_type_var.get()),
                   dest_dir=dest_var.get().strip(), mode=mode_var.get())
        cfg['language'] = _LANG_TAG
        save_config(cfg)
        root.destroy()

    root.protocol('WM_DELETE_WINDOW', on_close)

    # 语言菜单
    menubar = tk.Menu(root)
    lang_menu = tk.Menu(menubar, tearoff=0)
    for tag in TAGS:
        lang_menu.add_radiobutton(
            label=BY_TAG[tag]['name'],
            command=lambda tg=tag: _switch_language(tg, root))
    menubar.add_cascade(label=L('menu_lang'), menu=lang_menu)
    menubar.add_command(label=L('menu_about'), command=_show_about)
    root.config(menu=menubar)

    # 自动恢复上次任务
    if cfg.get('task_active') and cfg.get('source_dir') and cfg.get('dest_dir'):
        if cfg['mode'] == 'timed':
            nr = cfg.get('next_run')
            if cfg['timed'].get('repeat_daily') and nr:
                while nr <= time.time():
                    nr += 86400
            if nr and nr > time.time():
                start_task(from_autostart=True)
                log(L('log_auto_restore_timed'))
        else:
            start_task(from_autostart=True)
            log(L('log_auto_restore_cd'))
    if auto:
        log(L('log_auto_launched'))
    root.after(200, flush_log)
    root.after(500, refresh_status)
    root.mainloop()


def _switch_language(tag, root):
    """运行时切换语言：保存配置并重启界面。"""
    real = set_language(tag)
    cfg = load_config()
    cfg['language'] = real
    save_config(cfg)
    # 关闭当前窗口并重新进入 GUI（保留任务配置）
    try:
        root.destroy()
    except Exception:
        pass
    run_gui(auto=False)


def _show_about():
    """自定义关于窗口：可设置应用图标，仓库地址可点击打开。"""
    import tkinter as tk
    from tkinter import ttk

    dlg = tk.Toplevel()
    dlg.title('%s AutoPacker' % L('menu_about'))
    dlg.resizable(False, False)
    dlg.withdraw()  # 先隐藏，设置图标/RTL 后再显示，避免闪现系统图标

    head = ttk.Label(dlg, text='AutoPacker', font=('Segoe UI', 14, 'bold'))
    head.pack(padx=(28, 28), pady=(20, 8))
    ttk.Label(dlg, text='%s: %s' % (L('a_author'), APP_AUTHOR)).pack(padx=(28, 28))
    ttk.Label(dlg, text='%s:' % L('a_repo')).pack(anchor='w', padx=(28, 28), pady=(10, 0))
    link = tk.Label(dlg, text=APP_REPO, fg='#0563C1', cursor='hand2',
                    font=('Segoe UI', 9, 'underline'))
    link.pack(padx=(48, 28))

    def _open_repo(_e=None):
        try:
            import webbrowser
            webbrowser.open(APP_REPO)
        except Exception:
            pass
    link.bind('<Button-1>', _open_repo)

    ttk.Label(dlg, text=L('a_count') % len(TAGS)).pack(
        padx=(28, 28), pady=(12, 4))
    ttk.Button(dlg, text=L('a_ok'), command=dlg.destroy).pack(pady=(8, 18))

    dlg.update_idletasks()
    try:
        _apply_rtl(int(dlg.frame(), 16))  # ar-SA 下关于窗口同样 RTL
    except Exception:
        pass
    # 居中于父窗口并置顶
    try:
        dlg.transient(dlg.master)
        dlg.grab_set()
        x = dlg.master.winfo_x() + (dlg.master.winfo_width() - dlg.winfo_width()) // 2
        y = dlg.master.winfo_y() + (dlg.master.winfo_height() - dlg.winfo_height()) // 2
        dlg.geometry('+%d+%d' % (max(0, x), max(0, y)))
    except Exception:
        pass
    dlg.deiconify()

    def _deferred_icon():
        try:
            _set_window_icon(int(dlg.frame(), 16))  # 关于窗口也用自定义图标
        except Exception:
            pass
    dlg.after(0, _deferred_icon)
    dlg.after(300, _deferred_icon)
    link.focus_set()


def main():
    global _LANG_TAG
    parser = argparse.ArgumentParser(description=APP_DISPLAY_ZH)
    parser.add_argument('--auto', action='store_true',
                        help='开机自启动模式（自动恢复任务）')
    parser.add_argument('--selftest', action='store_true',
                        help='无界面自测核心逻辑')
    parser.add_argument('--lang', default='',
                        help='BCP 47 语言标签，如 zh-CN / ar-SA')
    parser.add_argument('--list-langs', action='store_true',
                        help='列出全部支持的语言')
    parser.add_argument('--dump-lang', action='store_true',
                        help='输出当前语言的关键字段（诊断用）')
    args = parser.parse_args()

    if args.list_langs:
        lines = ['%s  %s' % (e['tag'], e['name']) for e in LOCALES]
        try:
            print('\n'.join(lines))
        except UnicodeEncodeError:
            # GBK 控制台无法输出部分语言名，回退为纯 ASCII 标签
            print('\n'.join(e['tag'] for e in LOCALES))
        return 0

    cfg = load_config()
    if args.lang:
        tag = resolve_tag(args.lang)
        if tag is None:
            print('不支持的语言: %s' % args.lang, file=sys.stderr)
            return 2
    elif cfg.get('language'):
        tag = resolve_tag(cfg['language'])
    else:
        tag = _system_tag()
    set_language(tag or 'zh-CN')

    if args.dump_lang:
        import json as _j
        keys = ['tag', 'title', 'font', 'rtl', 'grp_paths', 'btn_start',
                'st_ready', 'menu_about', 'err_time_invalid',
                'a_author', 'a_repo', 'a_count', 'a_ok']
        obj = {k: _LOC.get(k) for k in keys}
        obj['_effective_tag'] = _LANG_TAG
        text = _j.dumps(obj, ensure_ascii=False)
        # 优先写 UTF-8 文件（避开控制台 GBK 编码）
        dump_path = os.environ.get('AP_DUMP_FILE')
        if dump_path:
            try:
                with open(dump_path, 'w', encoding='utf-8') as f:
                    f.write(text)
            except OSError:
                pass
        print(text.encode('ascii', 'backslashreplace').decode('ascii'))
        return 0

    if args.selftest:
        return selftest()
    run_gui(auto=args.auto)
    return 0


if __name__ == '__main__':
    sys.exit(main())
