"""Local, unprivileged Linux security observations and bounded file snapshots.

No network probes, shell commands, privilege escalation or automatic remediation.
"""
from __future__ import annotations

import fcntl
import hashlib
import ipaddress
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import threading
from datetime import datetime, timezone

VERSION = "1.0.0"
SCHEMA = 1
EXCLUDED_DIRS = {".git", "node_modules", ".venv", "__pycache__", ".cache"}
MAX_FILES = 10_000
MAX_ENTRIES = 20_000
MAX_FILE_BYTES = 64 * 1024**2
MAX_TOTAL_BYTES = 256 * 1024**2
MAX_JSON_BYTES = 16 * 1024**2


class GuardianError(RuntimeError):
    pass


class Cancelled(GuardianError):
    pass


def now():
    return datetime.now(timezone.utc).isoformat()


def boundary(cancel):
    if cancel is not None and cancel.is_set():
        raise Cancelled("عملیات لغو شد؛ خط مبنا جایگزین نشد.")


def private_directory(path):
    path = Path(path).absolute()
    for ancestor in (path, *path.parents):
        if ancestor.is_symlink():
            raise GuardianError("مسیر ذخیره‌سازی نباید symlink باشد.")
    path.mkdir(parents=True, exist_ok=True, mode=0o700)
    if path.stat().st_uid != os.getuid():
        raise GuardianError("پوشهٔ ذخیره‌سازی متعلق به کاربر فعلی نیست.")
    path.chmod(0o700)
    return path


def atomic_json(target, value):
    """Private temp + rename: do not follow an existing destination symlink."""
    target = Path(target)
    if target.is_symlink():
        raise GuardianError("مقصد گزارش symlink است؛ ذخیره انجام نشد.")
    fd, name = tempfile.mkstemp(prefix=".guardian-", dir=target.parent)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(value, stream, ensure_ascii=False, indent=2)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(name, target)
    finally:
        Path(name).unlink(missing_ok=True)


def read_json(path):
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "r", encoding="utf-8") as stream:
        info = os.fstat(stream.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_size > MAX_JSON_BYTES:
            raise GuardianError("فایل JSON معمولی نیست یا بیش از حد بزرگ است.")
        try:
            return json.load(stream)
        except (ValueError, UnicodeError) as error:
            raise GuardianError("فایل JSON معتبر نیست.") from error


def run_readonly(argv):
    """Only callers below supply fixed diagnostic argv; never use shell=True."""
    try:
        result = subprocess.run(argv, stdin=subprocess.DEVNULL, capture_output=True,
                                text=True, errors="replace", timeout=10,
                                env={**os.environ, "LC_ALL": "C", "LANG": "C"})
        output = (result.stdout + "\n" + result.stderr).strip()
        if len(output) > 2 * 1024**2:
            return {"ok": False, "code": result.returncode, "output": "Diagnostic output exceeded limit."}
        return {"ok": result.returncode == 0, "code": result.returncode, "output": output}
    except (OSError, subprocess.TimeoutExpired) as error:
        return {"ok": False, "code": None, "output": str(error)}


def finding(check, status, evidence, advice):
    return {"check": check, "status": status, "evidence": evidence, "advice": advice}


def endpoint_scope(endpoint):
    host = endpoint.rsplit(":", 1)[0].strip("[]").split("%", 1)[0]
    if host in ("*", "0.0.0.0", "::"):
        return "wildcard"
    try:
        address = ipaddress.ip_address(host)
        if address.is_loopback or (getattr(address, "ipv4_mapped", None) and address.ipv4_mapped.is_loopback):
            return "loopback"
        return "interface"
    except ValueError:
        return "unknown"


def parse_ss(output):
    ports = []
    for line in output.splitlines():
        if not line.strip():
            continue
        fields = line.split(None, 6)
        if len(fields) < 6 or fields[0] not in ("tcp", "udp"):
            raise GuardianError("قالب خروجی ss شناخته نشد؛ نتیجه نامشخص است.")
        ports.append({"protocol": fields[0], "state": fields[1], "local": fields[4],
                      "scope": endpoint_scope(fields[4]),
                      "process": fields[6] if len(fields) > 6 else "unknown (permission/visibility)"})
    return ports


def ports_check():
    command = shutil.which("ss")
    if not command:
        return [], finding("پورت‌ها", "unknown", "ss در مسیر اجرای برنامه موجود نیست.", "بستهٔ iproute2 را در Mint بررسی کن.")
    result = run_readonly([command, "-H", "-lntup"])
    if not result["ok"]:
        return [], finding("پورت‌ها", "unknown", result["output"], "ممکن است دسترسی یا ابزار کافی نباشد؛ خالی‌بودن پورت‌ها اثبات نشده است.")
    try:
        ports = parse_ss(result["output"])
    except GuardianError as error:
        return [], finding("پورت‌ها", "unknown", str(error), "خروجی ss را دستی بررسی کن.")
    exposed = sum(port["scope"] in ("wildcard", "interface") for port in ports)
    return ports, finding("پورت‌ها", "review" if exposed else "info",
                          f"{len(ports)} TCP/UDP listening/bound endpoints; {exposed} non-loopback bindings.",
                          "اتصال به همهٔ رابط‌ها به معنی دسترسی از اینترنت نیست؛ فایروال، NAT و نیاز واقعی هر سرویس را بررسی کن. نام همهٔ پردازش‌ها بدون دسترسی بیشتر دیده نمی‌شود.")


def ufw_check():
    command = shutil.which("ufw")
    if not command and Path("/usr/sbin/ufw").is_file():
        command = "/usr/sbin/ufw"
    if not command:
        return finding("فایروال UFW", "unknown", "UFW پیدا نشد.", "این ابزار فقط UFW را می‌سنجد؛ نبود UFW به معنی نبود nftables یا فایروال میزبان نیست.")
    result = run_readonly([command, "status", "verbose"])
    output = result["output"]
    if not result["ok"]:
        return finding("فایروال UFW", "unknown", output, "برای مشاهدهٔ دستی، sudo ufw status verbose را در ترمینال Mint اجرا کن؛ برنامه رمز یا دسترسی root نمی‌گیرد.")
    if output.startswith("Status: active"):
        return finding("فایروال UFW", "info", output, "UFW فعال گزارش شده؛ این نتیجه درست‌بودن قوانین یا امنیت کامل را ثابت نمی‌کند.")
    if output.startswith("Status: inactive"):
        return finding("فایروال UFW", "review", output, "UFW غیرفعال گزارش شده؛ پیش از تغییر، نیاز سرویس‌ها و مسیر دسترسی را بررسی کن. برنامه تغییری نمی‌دهد.")
    return finding("فایروال UFW", "unknown", output, "قالب وضعیت قابل تشخیص نبود.")


def ssh_checks(cancel=None):
    findings = []
    systemctl = shutil.which("systemctl")
    for unit in ("ssh.service", "ssh.socket"):
        boundary(cancel)
        result = run_readonly([systemctl, "is-active", unit]) if systemctl else {"output": "systemctl unavailable", "code": None}
        state = result["output"].strip()
        known = result["code"] in (0, 3) and state in ("active", "inactive", "failed", "activating", "deactivating")
        findings.append(finding(unit, "review" if known and state == "active" else "info" if known else "unknown", state,
                                "فعال‌بودن SSH لزوماً آسیب‌پذیری نیست؛ نیاز واقعی و محدودیت شبکه را بررسی کن. وضعیت socket جدا از service بررسی می‌شود."))
    boundary(cancel)
    sshd = shutil.which("sshd") or ("/usr/sbin/sshd" if Path("/usr/sbin/sshd").is_file() else None)
    result = run_readonly([sshd, "-T"]) if sshd else {"ok": False, "output": "sshd not found"}
    if not result["ok"]:
        findings.append(finding("پیکربندی مؤثر SSH", "unknown", result["output"],
                                "sshd -T بدون دسترسی بیشتر موفق نشد یا ابزار نصب نیست. فایل‌های config به‌صورت حدسی تفسیر نمی‌شوند."))
        return findings
    options = dict(line.split(None, 1) for line in result["output"].splitlines() if len(line.split(None, 1)) == 2)
    for key in ("permitrootlogin", "passwordauthentication", "pubkeyauthentication", "permitemptypasswords"):
        value = options.get(key, "unknown")
        risky = (key in ("permitrootlogin", "passwordauthentication", "permitemptypasswords") and value == "yes") or (key == "pubkeyauthentication" and value == "no")
        findings.append(finding(key, "unknown" if value == "unknown" else "review" if risky else "info", value,
                                "تنظیم پیش‌فرض حاصل از sshd -T است؛ Match برای کاربر/آدرس خاص و تنظیمات daemon در حال اجرا ممکن است متفاوت باشد. پیش از تغییر، روش ورود جایگزین را حفظ کن."))
    return findings


def inspect_system(cancel=None):
    boundary(cancel)
    ports, port_finding = ports_check()
    boundary(cancel)
    firewall = ufw_check()
    boundary(cancel)
    ssh = ssh_checks(cancel)
    boundary(cancel)
    return {"kind": "system", "version": VERSION, "timestamp_utc": now(),
            "ports": ports, "findings": [port_finding, firewall, *ssh],
            "limits": "Local, unprivileged snapshot only. No remote scan, no guarantee of safety. Unknown is not safe. Process visibility is limited."}


def validate_root(root):
    root = Path(os.path.abspath(Path(root).expanduser()))
    for ancestor in (root, *root.parents):
        if ancestor.is_symlink():
            raise GuardianError("پوشهٔ انتخابی و مسیر والد آن نباید symlink باشند.")
    if not root.is_dir():
        raise GuardianError("پوشهٔ انتخابی موجود نیست.")
    return root


def snapshot(root, state=None, cancel=None):
    """Hash regular files only via dir-fds; never open symlinks/FIFOs/devices.

    Concurrently modified or unreadable files fail the entire snapshot. A
    successful run is still a point-in-time best effort, NOT an atomic FS image.
    """
    root = validate_root(root)
    root_identity = root.stat()
    excluded_state = Path(state).resolve() if state else None
    if excluded_state and (root == excluded_state or root.is_relative_to(excluded_state)):
        raise GuardianError("پوشهٔ دادهٔ خود نگهبان را به‌عنوان هدف انتخاب نکن.")
    files, skipped = {}, []
    entries = total = 0

    def walk_error(error):
        raise GuardianError(f"خواندن پوشه ممکن نبود: {error}")

    try:
        for directory, dirs, names, directory_fd in os.fwalk(root, topdown=True, onerror=walk_error, follow_symlinks=False):
            boundary(cancel)
            if Path(directory) == root:
                opened_root = os.fstat(directory_fd)
                if (opened_root.st_dev, opened_root.st_ino) != (root_identity.st_dev, root_identity.st_ino):
                    raise GuardianError("پوشهٔ انتخابی پیش از شروع خواندن عوض شد.")
            entries += len(dirs) + len(names)
            if entries > MAX_ENTRIES:
                raise GuardianError("تعداد ورودی‌ها از ۲۰۰۰۰ بیشتر است؛ پوشهٔ کوچک‌تر انتخاب کن.")
            for name in list(dirs):
                path = Path(directory) / name
                if name in EXCLUDED_DIRS or path == excluded_state or path.is_symlink():
                    dirs.remove(name)
                    skipped.append(str(path.relative_to(root)))
            for name in sorted(names):
                boundary(cancel)
                relative = str((Path(directory) / name).relative_to(root))
                metadata = os.stat(name, dir_fd=directory_fd, follow_symlinks=False)
                if not stat.S_ISREG(metadata.st_mode):
                    skipped.append(relative)
                    continue
                if len(files) >= MAX_FILES or metadata.st_size > MAX_FILE_BYTES or total + metadata.st_size > MAX_TOTAL_BYTES:
                    raise GuardianError("حد اسکن فایل رسید: ۱۰۰۰۰ فایل، هر فایل ۶۴ MiB، مجموع ۲۵۶ MiB؛ پوشهٔ کوچک‌تر انتخاب کن.")
                fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=directory_fd)
                with os.fdopen(fd, "rb") as stream:
                    before = os.fstat(stream.fileno())
                    if not stat.S_ISREG(before.st_mode) or (before.st_dev, before.st_ino) != (metadata.st_dev, metadata.st_ino):
                        raise GuardianError("نوع یا هویت فایل هنگام بررسی عوض شد؛ دوباره تلاش کن.")
                    digest = hashlib.sha256()
                    read_bytes = 0
                    while chunk := stream.read(1024 * 1024):
                        boundary(cancel)
                        read_bytes += len(chunk)
                        if read_bytes > MAX_FILE_BYTES or total + read_bytes > MAX_TOTAL_BYTES:
                            raise GuardianError("حجم خواندن از حد اسکن عبور کرد.")
                        digest.update(chunk)
                    after = os.fstat(stream.fileno())
                    current_name = os.stat(name, dir_fd=directory_fd, follow_symlinks=False)
                    if (after.st_dev, after.st_ino) != (current_name.st_dev, current_name.st_ino):
                        raise GuardianError(f"نام فایل هنگام خواندن جایگزین شد: {relative}")
                    signature = lambda item: (item.st_size, item.st_mtime_ns, item.st_ctime_ns, item.st_mode, item.st_uid, item.st_gid)
                    if signature(before) != signature(after) or read_bytes != after.st_size:
                        raise GuardianError(f"فایل هنگام خواندن تغییر کرد: {relative}")
                    files[relative] = {"sha256": digest.hexdigest(), "size": after.st_size,
                                       "mode": stat.S_IMODE(after.st_mode), "uid": after.st_uid, "gid": after.st_gid}
                    total += read_bytes
    except OSError as error:
        raise GuardianError(f"اسکن کامل نشد؛ خط مبنا عوض نشد: {error}") from error
    boundary(cancel)
    # Detect replacement of the selected directory itself during the walk.
    validate_root(root)
    final_identity = root.stat()
    if (root_identity.st_dev, root_identity.st_ino) != (final_identity.st_dev, final_identity.st_ino):
        raise GuardianError("پوشهٔ انتخابی هنگام اسکن جایگزین شد؛ دوباره بررسی کن.")
    return {"schema": SCHEMA, "root": str(root), "created_utc": now(), "files": files,
            "policy": {"excluded_dirs": sorted(EXCLUDED_DIRS), "regular_files_only": True,
                       "state_excluded": str(excluded_state) if excluded_state else None,
                       "max_files": MAX_FILES, "max_entries": MAX_ENTRIES, "max_file_bytes": MAX_FILE_BYTES, "max_total_bytes": MAX_TOTAL_BYTES},
            "coverage": {"file_count": len(files), "bytes_hashed": total, "skipped": sorted(skipped)}}


def validate_baseline(data):
    if not isinstance(data, dict) or data.get("schema") != SCHEMA or not isinstance(data.get("files"), dict) or len(data["files"]) > MAX_FILES:
        raise GuardianError("ساختار یا نسخهٔ خط مبنا معتبر نیست.")
    if not isinstance(data.get("root"), str) or not Path(data["root"]).is_absolute() or not isinstance(data.get("policy"), dict):
        raise GuardianError("مسیر یا سیاست خط مبنا معتبر نیست.")
    for path, item in data["files"].items():
        if Path(path).is_absolute() or ".." in Path(path).parts or not isinstance(item, dict):
            raise GuardianError("مسیر ورودی خط مبنا معتبر نیست.")
        if not isinstance(item.get("sha256"), str) or len(item["sha256"]) != 64 or any(c not in "0123456789abcdef" for c in item["sha256"]):
            raise GuardianError("هش خط مبنا معتبر نیست.")
        if any(type(item.get(key)) is not int for key in ("size", "mode", "uid", "gid")):
            raise GuardianError("متادیتای خط مبنا معتبر نیست.")
    return data


def compare(old, new):
    validate_baseline(old)
    validate_baseline(new)
    if old["root"] != new["root"] or old["policy"] != new["policy"]:
        raise GuardianError("مسیر یا سیاست اسکن با خط مبنا یکسان نیست؛ مقایسه انجام نشد.")
    a, b = old["files"], new["files"]
    common = a.keys() & b.keys()
    return {"added": sorted(b.keys() - a.keys()), "removed": sorted(a.keys() - b.keys()),
            "content_changed": sorted(k for k in common if a[k]["sha256"] != b[k]["sha256"]),
            "metadata_changed": sorted(k for k in common if any(a[k][v] != b[k][v] for v in ("mode", "uid", "gid"))),
            "coverage_changed": old.get("coverage", {}).get("skipped", []) != new.get("coverage", {}).get("skipped", [])}


class Guardian:
    def __init__(self, state=None):
        self.state = private_directory(state or Path.home() / ".local/state/cafferiva-security-guardian")
        self.cancel = threading.Event()
        self.lock = None

    def acquire(self):
        fd = os.open(self.state / "operation.lock", os.O_WRONLY | os.O_CREAT | os.O_NOFOLLOW, 0o600)
        self.lock = os.fdopen(fd, "w")
        try:
            fcntl.flock(self.lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as error:
            self.release()
            raise GuardianError("نمونهٔ دیگری از نگهبان یا نصب‌کننده باز است.") from error

    def release(self):
        if self.lock:
            self.lock.close()
            self.lock = None

    @property
    def baseline_path(self):
        return self.state / "baseline.json"

    def create_baseline(self, root):
        data = snapshot(root, self.state, self.cancel)
        boundary(self.cancel)
        atomic_json(self.baseline_path, data)
        return {"kind": "baseline", "version": VERSION, "timestamp_utc": now(),
                "root": data["root"], "coverage": data["coverage"],
                "note": "Baseline records current state, not proof that these files are clean."}

    def compare_baseline(self):
        old = validate_baseline(read_json(self.baseline_path))
        new = snapshot(old["root"], self.state, self.cancel)
        return {"kind": "comparison", "version": VERSION, "timestamp_utc": now(), "root": new["root"],
                "changes": compare(old, new), "coverage": new["coverage"],
                "note": "Changes are not proof of malware. Baseline was NOT updated. No changes is not proof of safety."}

    def save_report(self, report):
        atomic_json(self.state / "last-report.json", report)
