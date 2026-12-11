#!/usr/bin/env python3
"""How long settings takes to open, the way the candidate window's gear opens it.

Starts the settings app as the input method does (CreateProcess on the
executable), watches for its window from outside, and reads the app's own
times (LOCALPINYINIME_STARTUP_TRACE, electron/main.ts). Two cases:

  cold  nothing is running: a new process starts, Electron starts, the window
        loads its page and reads the settings;
  hot   the app waits in the background (panelResident): a second process
        hands the request to it and exits.

Every run uses the same data folder (--data, kept between runs), so Chromium
always finds the profile it made before. A Chromium profile made from scratch
checks whether the Windows password is empty, which Windows records as a
failed sign-in: never point --data at a new folder for each run.

  python settings-startup-timing.py --exe <LocalPinyinSettings.exe> --data <folder> --runs 6
  python settings-startup-timing.py --exe <electron.exe> --app <desktop> --bridge <bridge.exe> --data <folder>
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import json
import os
import shutil
import statistics
import subprocess
import sys
import time
from pathlib import Path

user32 = ctypes.WinDLL('user32', use_last_error=True)
dwmapi = ctypes.WinDLL('dwmapi')
winmm = ctypes.WinDLL('winmm')
WNDENUMPROC = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
user32.EnumWindows.argtypes = [WNDENUMPROC, wt.LPARAM]
user32.GetWindowThreadProcessId.argtypes = [wt.HWND, ctypes.POINTER(wt.DWORD)]
user32.IsWindowVisible.argtypes = [wt.HWND]
user32.GetClassNameW.argtypes = [wt.HWND, wt.LPWSTR, ctypes.c_int]
user32.GetWindowTextW.argtypes = [wt.HWND, wt.LPWSTR, ctypes.c_int]
user32.GetWindowRect.argtypes = [wt.HWND, ctypes.POINTER(wt.RECT)]
user32.PostMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM]
dwmapi.DwmGetWindowAttribute.argtypes = [wt.HWND, wt.DWORD, ctypes.c_void_p, wt.DWORD]
WM_CLOSE = 0x0010
DWMWA_CLOAKED = 14
PANEL_TITLE = '本地拼音 · 工具面板'
PAGE_TITLE = 'Local Pinyin · 设置'


def now_ms() -> float:
    return time.time_ns() / 1e6


def settings_windows(pids: set[int]) -> list[tuple[int, str]]:
    """Visible, uncloaked top-level Chromium windows of these processes, except the panel."""
    found: list[tuple[int, str]] = []

    def visit(hwnd, _):
        if not user32.IsWindowVisible(hwnd):
            return True
        pid = wt.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        if pid.value not in pids:
            return True
        name = ctypes.create_unicode_buffer(64)
        user32.GetClassNameW(hwnd, name, 64)
        if name.value != 'Chrome_WidgetWin_1':
            return True
        title = ctypes.create_unicode_buffer(128)
        user32.GetWindowTextW(hwnd, title, 128)
        rect = wt.RECT()
        user32.GetWindowRect(hwnd, ctypes.byref(rect))
        cloaked = wt.DWORD()
        dwmapi.DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, ctypes.byref(cloaked), ctypes.sizeof(cloaked))
        if title.value != PANEL_TITLE and rect.right - rect.left > 200 and not cloaked.value:
            found.append((hwnd, title.value))
        return True

    user32.EnumWindows(WNDENUMPROC(visit), 0)
    return found


def read_trace(path: Path) -> list[dict]:
    try:
        return [json.loads(line) for line in path.read_text(encoding='utf-8').splitlines() if line.strip()]
    except FileNotFoundError:
        return []


def prepare_data(data: Path, resident: bool) -> None:
    root = data / 'LocalPinyinIME'
    root.mkdir(parents=True, exist_ok=True)
    profile = root / 'desktop'
    profile.mkdir(exist_ok=True)
    # A used profile's Local State says the password check was done.
    local_state = profile / 'Local State'
    used = Path(os.environ.get('LOCALAPPDATA', '')) / 'LocalPinyinIME' / 'desktop' / 'Local State'
    if not local_state.exists() and used.exists():
        shutil.copyfile(used, local_state)
    settings = {
        'candidateWindow': {'theme': 'system', 'showKeyHints': True, 'textSize': 'level4', 'style': 'flow'},
        # The clipboard recorder stays off: starting it would register it to run at sign-in.
        'inputMode': {'clipboardHistory': 'off', 'panelResident': resident},
    }
    (root / 'settings.json').write_text(json.dumps(settings, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    # No update check: it would go online in the middle of a run.
    (profile / 'update.json').write_text(json.dumps({'autoCheck': False}) + '\n', encoding='utf-8')


class Launcher:
    def __init__(self, args):
        self.args = args
        self.data = Path(args.data).resolve()
        self.traces = self.data / 'traces'
        self.traces.mkdir(parents=True, exist_ok=True)

    def command(self) -> list[str]:
        # The run's window may open behind the window in front (this script
        # is not the foreground application the input method would be):
        # Chromium then stops drawing it, so it is told to keep drawing.
        return [self.args.exe] + ([self.args.app] if self.args.app else []) + ['--disable-backgrounding-occluded-windows']

    def environment(self, trace: Path) -> dict:
        env = {k: v for k, v in os.environ.items()
               if k not in ('ELECTRON_RUN_AS_NODE', 'LOCALPINYINIME_USER_LEXICON_PATH', 'LOCALPINYINIME_DIAGNOSTICS')}
        env['LOCALPINYINIME_LOCALAPPDATA'] = str(self.data)
        env['LOCALPINYINIME_STARTUP_TRACE'] = str(trace)
        if self.args.bridge:
            env['LOCALPINYINIME_BRIDGE_PATH'] = self.args.bridge
        return env

    def start(self, trace: Path) -> tuple[subprocess.Popen, float]:
        cwd = str(Path(self.args.exe).parent)
        started = now_ms()
        process = subprocess.Popen(self.command(), cwd=cwd, env=self.environment(trace),
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return process, started

    def watch(self, pids: set[int], started: float, trace: Path, timeout: float = 20.0) -> dict:
        """Times since `started`: when the window is visible, and the app's own steps after it."""
        result: dict = {}
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if 'visible' not in result or 'titled' not in result:
                windows = settings_windows(pids)
                if windows and 'visible' not in result:
                    result['visible'] = now_ms() - started
                    result['hwnd'] = windows[0][0]
                # The page's own title: its HTML has arrived.
                if any(title == PAGE_TITLE for _, title in windows):
                    result['titled'] = now_ms() - started
            if self.args.external:
                if 'titled' in result:
                    return result
                time.sleep(0.002)
                continue
            events = [e for e in read_trace(trace) if e['at'] >= started - 1]
            usable = next((e for e in events if e['event'] == 'usable'), None)
            if 'visible' in result and usable:
                for event in events:
                    name = event['event']
                    if name == 'usable':
                        origin = event['origin']
                        if event.get('contentfulPaint') is not None:
                            result['paint'] = origin + event['contentfulPaint'] - started
                        result['usable'] = origin + event['usable'] - started
                        if event.get('painted') is not None:
                            result['painted'] = origin + event['painted'] - started
                        for step in ('html', 'parsed', 'script'):
                            if event.get(step) is not None:
                                result[step] = origin + event[step] - started
                    elif name not in result:
                        result[name] = event['at'] - started
                return result
            time.sleep(0.002)
        raise TimeoutError(f'settings did not open within {timeout} s: {result}')


def kill_tree(pid: int) -> None:
    subprocess.run(['taskkill', '/PID', str(pid), '/T', '/F'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def close_window(hwnd: int, pids: set[int]) -> None:
    user32.PostMessageW(hwnd, WM_CLOSE, 0, 0)
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline and settings_windows(pids):
        time.sleep(0.02)


def cold_runs(launcher: Launcher, runs: int) -> list[dict]:
    prepare_data(launcher.data, resident=False)
    results = []
    for index in range(runs):
        trace = launcher.traces / f'cold-{index}.jsonl'
        trace.unlink(missing_ok=True)
        process, started = launcher.start(trace)
        try:
            results.append(launcher.watch({process.pid}, started, trace))
        finally:
            kill_tree(process.pid)
            process.wait(timeout=10)
        time.sleep(launcher.args.pause)
    return results


def hot_runs(launcher: Launcher, runs: int) -> list[dict]:
    prepare_data(launcher.data, resident=True)
    trace = launcher.traces / 'hot.jsonl'
    trace.unlink(missing_ok=True)
    resident, started = launcher.start(trace)
    pids = {resident.pid}
    results = []
    try:
        first = launcher.watch(pids, started, trace)
        close_window(first['hwnd'], pids)
        time.sleep(launcher.args.pause)
        for _ in range(runs):
            second, started = launcher.start(trace)
            result = launcher.watch(pids, started, trace)
            second.wait(timeout=10)
            result['second-exit'] = now_ms() - started
            results.append(result)
            close_window(result['hwnd'], pids)
            time.sleep(launcher.args.pause)
    finally:
        kill_tree(resident.pid)
        resident.wait(timeout=10)
    return results


COLUMNS = ['visible', 'titled', 'main', 'ready', 'second-instance', 'window', 'shown', 'state', 'html', 'parsed',
           'paint', 'loaded', 'script', 'usable', 'painted']


def summary(name: str, results: list[dict], warmup: int) -> dict:
    kept = results[warmup:] or results
    table = {}
    for column in COLUMNS:
        values = [r[column] for r in kept if column in r]
        if values:
            table[column] = {'median': round(statistics.median(values)), 'min': round(min(values)), 'max': round(max(values)),
                             'runs': [round(v) for v in values]}
    print(f'\n{name}: {len(kept)} runs (first {warmup} not counted), ms after the launch')
    for column, value in table.items():
        print(f'  {column:16} median {value["median"]:5}  min {value["min"]:5}  max {value["max"]:5}  {value["runs"]}')
    return table


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--exe', required=True, help='LocalPinyinSettings.exe, or electron.exe with --app')
    parser.add_argument('--app', help='the desktop folder, for an unpackaged run')
    parser.add_argument('--bridge', help='LocalPinyinSettingsBridge.exe, for an unpackaged run')
    parser.add_argument('--data', required=True, help='a data folder kept between runs')
    parser.add_argument('--runs', type=int, default=6)
    parser.add_argument('--warmup', type=int, default=1)
    parser.add_argument('--mode', choices=['cold', 'hot', 'both'], default='both')
    parser.add_argument('--pause', type=float, default=2.0, help='seconds between runs')
    parser.add_argument('--json', help='write the results here')
    parser.add_argument('--external', action='store_true',
                        help='a build without LOCALPINYINIME_STARTUP_TRACE: only what shows from outside')
    args = parser.parse_args()
    winmm.timeBeginPeriod(1)
    launcher = Launcher(args)
    report = {}
    try:
        if args.mode in ('cold', 'both'):
            report['cold'] = summary('cold', cold_runs(launcher, args.runs + args.warmup), args.warmup)
        if args.mode in ('hot', 'both'):
            report['hot'] = summary('hot', hot_runs(launcher, args.runs + args.warmup), args.warmup)
    finally:
        winmm.timeEndPeriod(1)
    if args.json:
        Path(args.json).write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    return 0


if __name__ == '__main__':
    sys.exit(main())
