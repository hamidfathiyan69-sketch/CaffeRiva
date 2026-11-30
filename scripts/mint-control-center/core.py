"""CaffeRiva local workbench. Fixed, reviewable operations; never a remote shell."""
from __future__ import annotations

import fcntl
import json
import os
from pathlib import Path
import re
import selectors
import shlex
import shutil
import signal
import socket
import subprocess
import threading
import time
import urllib.request
from dataclasses import dataclass, asdict
from datetime import datetime, timezone

VERSION = "1.0.0"
REPOSITORY = "https://github.com/hamidfathiyan69-sketch/CaffeRiva.git"
BRANCH = "arena/88b7cdb6-cafferiva"
PACKAGES = ("git", "curl", "ca-certificates", "xz-utils")
HERE = Path(__file__).resolve().parent
ACTIONS = {
    "prepare": ("آماده‌سازی کامل", "۵ مرحله: بررسی فضا، ابزارهای سیستم، Node/npm، پروژه و وابستگی‌ها، Build.\nنصب سیستمی فقط با احراز هویت محلی؛ npm می‌تواند اسکریپت وابستگی‌ها را اجرا کند."),
    "inspect": ("بررسی وضعیت", "فقط بررسی محیط، منابع و نسخه‌ها؛ بدون نصب یا تغییر پروژه."),
    "tools": ("ابزارهای سیستم", "فقط بسته‌های مفقود Git/curl/CA/xz از apt. ارتقای کلی انجام نمی‌شود."),
    "node": ("آماده‌سازی Node/npm", "استفاده از Node مناسب موجود، یا nvm رسمی v0.41.0 و Node 22. بدون sudo/npm سراسری."),
    "dependencies": ("پروژه و وابستگی‌ها", "clone فقط اگر مقصد وجود ندارد؛ بدون pull/reset/تعویض شاخه.\nدر صورت نیاز npm ci اجرا می‌شود و node_modules بازسازی می‌شود."),
    "build": ("ساخت پروژه — Build", "اجرای npm run build در پروژهٔ مورد اعتماد؛ خروجی dist می‌تواند بازنویسی شود."),
    "test": ("آزمون واحد", "اجرای npm test؛ آزمون مرورگر و دانلود Playwright انجام نمی‌شود."),
    "audit": ("بررسی امنیت بسته‌ها", "npm audit --audit-level=high؛ نیازمند شبکه. هیچ audit fix اجرا نمی‌شود. خروج غیرصفر باید بررسی شود."),
    "cache": ("بررسی کش npm", "npm cache verify؛ بررسی/نگهداری کش npm، نه حذف اجباری آن."),
    "git": ("وضعیت Git", "فقط git status؛ بدون commit/push/pull/reset و بدون نمایش محتویات فایل‌ها."),
    "start": ("اجرای سایت", "Vite فقط روی 127.0.0.1:5173 داخل Mint؛ اگر پورت اشغال باشد متوقف می‌شود.\nسرور خارجی را تصاحب یا متوقف نمی‌کند."),
}


def redact(text: str) -> str:
    text = re.sub(r"(?i)(https?://)[^\s/@]+:[^\s/@]+@", r"\1[REDACTED]@", str(text))
    text = re.sub(r"\b(?:gh[pousr]_[A-Za-z0-9_]{8,}|github_pat_[A-Za-z0-9_]+|npm_[A-Za-z0-9]{8,})\b", "[REDACTED]", text)
    text = re.sub(r"(?i)(bearer\s+)[A-Za-z0-9._~+/=-]+", r"\1[REDACTED]", text)
    return re.sub(r"(?i)((?:password|token|api[_-]?key|secret)\s*[=:]\s*)[^\s,;]+", r"\1[REDACTED]", text)


class OperationError(RuntimeError):
    pass


class Cancelled(OperationError):
    pass


@dataclass
class Result:
    stage: str
    status: str
    detail: str


class Runner:
    def __init__(self, log: Path, emit=lambda text: None):
        self.log = log
        self.emit = emit
        self.cancel = threading.Event()
        self._write_lock = threading.Lock()
        log.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
        log.touch(mode=0o600, exist_ok=True)
        log.chmod(0o600)

    def write(self, text):
        clean = redact(text)
        with self._write_lock:
            with self.log.open("a", encoding="utf-8") as file:
                file.write(clean + ("" if clean.endswith("\n") else "\n"))
        self.emit(clean)

    def boundary(self):
        if self.cancel.is_set():
            raise Cancelled("لغو در مرز امن مرحله؛ مراحل بعدی اجرا نشدند.")

    @staticmethod
    def terminate(process):
        """Only process groups created by THIS object; never arbitrary PIDs/ports."""
        if process.poll() is not None:
            return
        try:
            os.killpg(process.pid, signal.SIGTERM)
            process.wait(timeout=8)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait(timeout=5)
        except ProcessLookupError:
            pass

    def run(self, argv, cwd=None, timeout=900, cancellable=True):
        self.boundary()
        self.write("$ " + shlex.join([str(x) for x in argv]))
        process = subprocess.Popen([str(x) for x in argv], cwd=cwd, stdin=subprocess.DEVNULL,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   start_new_session=True)
        start = time.monotonic()
        output, pending = [], b""
        try:
            with selectors.DefaultSelector() as selector:
                selector.register(process.stdout, selectors.EVENT_READ)
                while selector.get_map():
                    if cancellable and self.cancel.is_set():
                        raise Cancelled("عملیات لغو شد؛ در صورت قطع npm ci، نصب وابستگی‌ها باید دوباره بررسی شود.")
                    if timeout is not None and time.monotonic() - start > timeout:
                        raise OperationError("مهلت اجرای فرمان تمام شد؛ مرحله موفق ثبت نمی‌شود.")
                    for key, _ in selector.select(timeout=0.15):
                        chunk = os.read(key.fileobj.fileno(), 4096)
                        if not chunk:
                            selector.unregister(key.fileobj)
                            continue
                        pending += chunk
                        while b"\n" in pending or len(pending) > 16384:
                            if b"\n" in pending:
                                line, pending = pending.split(b"\n", 1)
                            else:
                                line, pending = pending[:16384], pending[16384:]
                            text = line.decode("utf-8", errors="replace")
                            self.write(text)
                            output.append(redact(text))
                            output = output[-120:]
                code = process.wait(timeout=10)
            if pending:
                text = pending.decode("utf-8", errors="replace")
                self.write(text)
                output.append(redact(text))
            if code != 0:
                raise OperationError(f"فرمان با کد {code} متوقف شد.\n" + "\n".join(output[-12:]))
            return "\n".join(output)
        except BaseException:
            self.terminate(process)
            raise
        finally:
            process.stdout.close()


def validate_project(path: Path, home: Path) -> Path:
    path = Path(os.path.abspath(path.expanduser()))
    base = home.resolve() / "Projects"
    if not path.is_relative_to(base) or path == base:
        raise OperationError("نسخهٔ اول فقط پروژه‌ای زیر HOME/Projects را می‌پذیرد.")
    for part in (path, *path.parents):
        if part.is_symlink():
            raise OperationError("مسیر پروژه نباید symlink باشد.")
        if part == home:
            break
    return path


def node_argv(*args):
    return ["/bin/bash", str(HERE / "node-toolchain.sh"), *args]


def dependency_tree_matches(lock, installed):
    expected = {k: v for k, v in lock.get("packages", {}).items() if k}
    actual = {k: v for k, v in installed.get("packages", {}).items() if k}
    if not expected or not actual:
        return False
    # Platform-specific OPTIONAL packages can legitimately be absent on Linux.
    required = {k for k, v in expected.items() if not v.get("optional", False)}
    if not required.issubset(actual):
        return False
    return all(k in expected and (v.get("version"), v.get("integrity")) ==
               (expected[k].get("version"), expected[k].get("integrity"))
               for k, v in actual.items())


def missing_packages():
    missing = []
    for package in PACKAGES:
        try:
            check = subprocess.run(["dpkg-query", "-W", "-f=${Status}", package], capture_output=True, text=True, timeout=10)
            if check.returncode != 0 or check.stdout.strip() != "install ok installed":
                missing.append(package)
        except (OSError, subprocess.TimeoutExpired):
            raise OperationError("بررسی apt/dpkg موفق نبود؛ هدف این ابزار Mint/Ubuntu است.")
    return missing


class Workbench:
    def __init__(self, project=None, home=None, state=None, emit=lambda text: None):
        self.home = Path(home or Path.home()).resolve()
        self.project = validate_project(Path(project or self.home / "Projects/CaffeRiva"), self.home)
        self.state = Path(state or self.home / ".local/state/cafferiva-control-center")
        self.state.mkdir(parents=True, exist_ok=True, mode=0o700)
        if self.state.is_symlink():
            raise OperationError("پوشهٔ گزارش نباید symlink باشد.")
        self.state.chmod(0o700)
        stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S") + f"-{os.getpid()}"
        self.runner = Runner(self.state / "logs" / (stamp + ".log"), emit)
        self.results: list[Result] = []
        self.overall_status = "not_started"
        self.current_action = None
        self.server = None
        self._server_file = None
        self._lock = None

    def acquire(self):
        if (self.state / "operation.lock").is_symlink():
            raise OperationError("Unexpected lock symlink.")
        self._lock = (self.state / "operation.lock").open("a")
        try:
            fcntl.flock(self._lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            self._lock.close()
            self._lock = None
            raise OperationError("یک پنل/عملیات دیگر باز است؛ هم‌زمان نصب نکن.")

    def release(self):
        if self._lock:
            self._lock.close()
            self._lock = None

    def info(self):
        free = shutil.disk_usage(self.home).free / 1024**3
        report = {"version": VERSION, "project": str(self.project), "guest_free_gib": round(free, 2),
                  "host_C_E": "Not visible from guest; check Windows separately", "python": os.sys.version.split()[0],
                  "server_owned_by_this_panel": self.server is not None and self.server.poll() is None}
        for name, argv in (("git", ["git", "--version"]), ("node_npm", node_argv("probe"))):
            try:
                out = subprocess.run(argv, capture_output=True, text=True, timeout=20, stdin=subprocess.DEVNULL)
                report[name] = redact(out.stdout.strip()) if out.returncode == 0 else "not ready (see toolchain/setup)"
            except (OSError, subprocess.TimeoutExpired):
                report[name] = "not available"
        return report

    def preflight(self):
        if os.geteuid() == 0:
            raise OperationError("پنل را با root یا sudo اجرا نکن؛ احراز هویت فقط برای apt است.")
        if shutil.disk_usage(self.home).free < 3 * 1024**3:
            raise OperationError("کمتر از 3 GiB فضای مهمان آزاد است؛ پیش از نصب فضا فراهم کن.")
        self.runner.write(json.dumps(self.info(), ensure_ascii=False, indent=2))
        return "فضای مهمان بررسی شد. فضای C/E میزبان از اینجا قابل اندازه‌گیری نیست. اتصال شبکه در فرمان‌های واقعی آزموده می‌شود."

    def system_tools(self):
        packages = missing_packages()
        if not packages:
            return "SKIP: بسته‌های سیستمی لازم موجودند."
        pkexec = shutil.which("pkexec")
        if not pkexec:
            raise OperationError("pkexec موجود نیست؛ از ترمینال Mint بستهٔ pkexec را با تأیید خودت نصب کن.")
        # Authentication is through the OS dialog. Never collect a password.
        # Do NOT interrupt dpkg/apt. Cancellation is honored after this step.
        self.runner.run([pkexec, "/usr/bin/apt-get", "update"], timeout=None, cancellable=False)
        self.runner.boundary()
        self.runner.run([pkexec, "/usr/bin/apt-get", "install", "-y", *packages], timeout=None, cancellable=False)
        if missing_packages():
            raise OperationError("بسته‌ها پس از نصب همچنان آماده نیستند.")
        return "بسته‌های مفقود نصب و دوباره بررسی شدند."

    def node(self):
        self.runner.run(node_argv("ensure"), timeout=1800)
        return self.runner.run(node_argv("probe"), timeout=30)

    def check_project(self):
        validate_project(self.project, self.home)
        if not self.project.is_dir() or not (self.project / ".git").is_dir():
            raise OperationError("پروژه دریافت نشده یا git checkout معمولی نیست؛ از دکمهٔ پروژه/وابستگی‌ها استفاده کن.")
        root = self.runner.run(["git", "-C", str(self.project), "rev-parse", "--show-toplevel"], timeout=20).strip()
        if Path(root).resolve() != self.project.resolve():
            raise OperationError("ریشهٔ Git با مسیر پروژه یکسان نیست.")
        remote = self.runner.run(["git", "-C", str(self.project), "config", "--get", "remote.origin.url"], timeout=20).strip()
        if remote.rstrip("/").removesuffix(".git") != REPOSITORY.removesuffix(".git"):
            raise OperationError("مخزن پروژه با پروفایل CaffeRiva یکسان نیست؛ فرمان پروژه اجرا نشد.")
        branch = self.runner.run(["git", "-C", str(self.project), "branch", "--show-current"], timeout=20).strip()
        if branch != BRANCH:
            raise OperationError("شاخه با پروفایل این جلسه فرق دارد؛ ابزار شاخه را خودکار عوض نمی‌کند.")
        for name in ("package.json", "package-lock.json"):
            file = self.project / name
            if not file.is_file() or file.is_symlink():
                raise OperationError(f"فایل معتبر {name} پیدا نشد.")
        package = json.loads((self.project / "package.json").read_text())
        if package.get("name") != "cafferiva-dish-orbit":
            raise OperationError("این پروژه با پروفایل آماده‌سازی هم‌خوان نیست.")
        return package

    def dependencies(self):
        validate_project(self.project, self.home)
        if not self.project.exists():
            self.project.parent.mkdir(parents=True, exist_ok=True)
            self.runner.run(["git", "clone", "--single-branch", "--branch", BRANCH, REPOSITORY, str(self.project)], timeout=900)
        self.check_project()
        self.runner.run(node_argv("probe"), timeout=30)
        if (self.project / "node_modules/.package-lock.json").is_file():
            # Version-tree validation, NOT a cryptographic integrity claim.
            lock = json.loads((self.project / "package-lock.json").read_text())
            installed = json.loads((self.project / "node_modules/.package-lock.json").read_text())
            if dependency_tree_matches(lock, installed):
                try:
                    self.runner.run(node_argv("npm", "ls", "--depth=0"), cwd=self.project, timeout=90)
                except Cancelled:
                    raise
                except OperationError:
                    self.runner.write("درخت وابستگی آماده نیست؛ npm ci لازم است.")
                else:
                    return "SKIP: درخت نسخه‌های نصب‌شده با lock هم‌خوان است؛ این بررسی تضمین سلامت بایت‌های همهٔ فایل‌ها نیست."
        self.runner.run(node_argv("npm", "ci"), cwd=self.project, timeout=1800)
        self.runner.run(node_argv("npm", "ls", "--depth=0"), cwd=self.project, timeout=90)
        return "npm ci و بررسی درخت وابستگی موفق شدند."

    def npm_action(self, *args):
        self.check_project()
        self.runner.run(node_argv("npm", *args), cwd=self.project, timeout=1200)
        return "فرمان با کد صفر تمام شد؛ خروجی گزارش را برای هشدارها بررسی کن."

    def perform(self, action):
        if action not in ACTIONS:
            raise OperationError("عملیات ناشناخته است.")
        self.results = []
        self.overall_status = "running"
        self.current_action = action
        self.save_report()
        phases = [("1/5 — بررسی", self.preflight), ("2/5 — ابزارهای سیستم", self.system_tools),
                  ("3/5 — Node/npm", self.node), ("4/5 — پروژه و وابستگی‌ها", self.dependencies),
                  ("5/5 — Build", lambda: self.npm_action("run", "build"))]
        direct = {"inspect": self.preflight, "tools": self.system_tools, "node": self.node,
                  "dependencies": self.dependencies, "build": lambda: self.npm_action("run", "build"),
                  "test": lambda: self.npm_action("test"), "audit": lambda: self.npm_action("audit", "--audit-level=high"),
                  "cache": lambda: self.runner.run(node_argv("npm", "cache", "verify"), timeout=300),
                  "git": lambda: self.runner.run(["git", "-C", str(self.project), "status", "--short", "--branch"], timeout=30),
                  "start": self.start_server}
        if action != "prepare":
            phases = [(ACTIONS[action][0], direct[action])]
        for title, operation in phases:
            self.runner.write("\n=== " + title + " ===")
            try:
                self.runner.boundary()
                detail = str(operation())
                status = "skipped" if detail.startswith("SKIP:") else "success"
                self.results.append(Result(title, status, redact(detail)))
                self.runner.write(detail)
                self.save_report()
            except Exception as error:
                status = "cancelled" if isinstance(error, Cancelled) else "failed"
                self.results.append(Result(title, status, redact(str(error))))
                self.overall_status = status
                self.save_report()
                raise
        if self.runner.cancel.is_set():
            self.overall_status = "cancelled"
            self.save_report()
            raise Cancelled("لغو درخواست شد؛ مراحل قبلی را در گزارش ببین.")
        self.overall_status = "success"
        self.save_report()
        return "عملیات تمام شد؛ وضعیت هر مرحله در گزارش ثبت شده است."

    def start_server(self):
        self.check_project()
        if self.server is not None and self.server.poll() is None:
            return "SKIP: سرور همین پنل از قبل اجراست."
        self.runner.run(node_argv("probe"), timeout=30)
        with socket.socket() as probe:
            try:
                probe.bind(("127.0.0.1", 5173))
            except OSError:
                raise OperationError("پورت 5173 اشغال است؛ پنل سرور دیگر را متوقف نمی‌کند. اگر Vite قبلی در ترمینال باز است، خودت Ctrl+C بزن.")
        log = self.state / "logs" / (f"server-{time.time_ns()}.log")
        self._server_file = log.open("x", encoding="utf-8")
        log.chmod(0o600)
        # Direct Vite, not arbitrary package.json dev scripts; both host and port fixed.
        self.server = subprocess.Popen(node_argv("npm", "exec", "--offline", "--", "vite", "--host", "127.0.0.1", "--port", "5173", "--strictPort"),
                                       cwd=self.project, stdin=subprocess.DEVNULL, stdout=self._server_file,
                                       stderr=subprocess.STDOUT, start_new_session=True)
        self.runner.write(f"Server log (review private data before sharing): {log}")
        try:
            deadline = time.monotonic() + 35
            while time.monotonic() < deadline:
                self.runner.boundary()
                if self.server.poll() is not None:
                    raise OperationError("Vite زودتر خارج شد:\n" + redact(log.read_text(errors="replace")[-6000:]))
                try:
                    with urllib.request.urlopen("http://127.0.0.1:5173/", timeout=0.8) as response:
                        if response.status == 200 and self.server.poll() is None:
                            return "سایت پاسخ HTTP 200 داد: http://127.0.0.1:5173/ — فقط داخل Mint."
                except OSError:
                    pass
                time.sleep(0.2)
            raise OperationError("سرور در مهلت تعیین‌شده پاسخ نداد.")
        except BaseException:
            self.stop_server()
            raise

    def stop_server(self):
        if self.server is None:
            return "سروری تحت مالکیت این پنل وجود ندارد؛ به فرایندهای دیگر دست زده نشد."
        Runner.terminate(self.server)
        self.server = None
        if self._server_file:
            self._server_file.close()
            self._server_file = None
        return "فقط سرور ساخته‌شده توسط همین پنل متوقف شد."

    def save_report(self):
        report = {"version": VERSION, "action": self.current_action, "status": self.overall_status,
                  "timestamp_utc": datetime.now(timezone.utc).isoformat(),
                  "project": str(self.project), "host_disk_space": "unknown; inspect C/E in Windows",
                  "results": [asdict(x) for x in self.results], "log": str(self.runner.log),
                  "privacy": "No .env is read. Redaction is best-effort; review before sharing."}
        target = self.state / "last-report.json"
        temp = target.with_suffix(".tmp")
        temp.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
        temp.chmod(0o600)
        temp.replace(target)
        return target


def desktop_quote(value):
    return '"' + str(value).replace('\\', '\\\\').replace('"', '\\"').replace('`', '\\`').replace('$', '\\$').replace('%', '%%') + '"'


def desktop_entry(install):
    return ("[Desktop Entry]\nType=Application\nVersion=1.0\nName=CaffeRiva Control Center\n"
            "Comment=دستیار محلی راه‌اندازی و اجرای پروژه\nIcon=applications-development\n"
            f"Exec=/usr/bin/python3 {desktop_quote(Path(install) / 'app.py')}\n"
            "Terminal=false\nCategories=Development;Utility;\nStartupNotify=true\n")


def set_autostart(home, install, enabled):
    directory = Path(home) / ".config/autostart"
    target = directory / "cafferiva-control-center.desktop"
    if directory.is_symlink() or target.is_symlink():
        raise OperationError("مسیر autostart غیرمنتظره است؛ تغییر انجام نشد.")
    if enabled:
        directory.mkdir(parents=True, exist_ok=True)
        target.write_text(desktop_entry(install), encoding="utf-8")
        target.chmod(0o600)
    else:
        target.unlink(missing_ok=True)
