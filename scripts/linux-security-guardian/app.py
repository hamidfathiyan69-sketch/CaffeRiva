#!/usr/bin/env python3
"""Native Mint UI. All security checks run in an unprivileged worker thread."""
from __future__ import annotations

import json
import os
from pathlib import Path
import queue
import sys
import threading
import tkinter as tk
from tkinter import ttk, filedialog, messagebox, scrolledtext

HERE = Path(__file__).resolve().parent
# In the source checkout share the already-tested Persian renderer. The ZIP
# places that renderer + its licensed dependencies beside this application.
if not (HERE / "rtl.py").is_file():
    sys.path.insert(0, str(HERE.parent / "mint-control-center"))
from rtl import visual, visual_lines, VisualDialogs
from guardian import Guardian, GuardianError, Cancelled, VERSION, inspect_system, atomic_json, read_json, validate_baseline

DIALOGS = VisualDialogs(messagebox)
STATUS = {"unknown": "نامشخص", "review": "نیاز به بررسی", "info": "اطلاعاتی"}


class App:
    def __init__(self, root, guardian=None):
        self.root = root
        self.guardian = guardian or Guardian()
        self.guardian.acquire()
        self.events = queue.Queue()
        self.busy = False
        self.last_report = None
        self.folder = None
        self.buttons = []
        root.title("CaffeRiva • Linux Security Guardian")
        root.geometry("1060x730")
        root.minsize(820, 600)
        root.configure(bg="#101820")
        style = ttk.Style(root)
        style.theme_use("clam")
        style.configure("TFrame", background="#101820")
        style.configure("TLabel", background="#101820", foreground="#dce5ed", font=("DejaVu Sans", 10))
        style.configure("TButton", font=("DejaVu Sans", 10), padding=8)
        style.configure("Accent.TButton", background="#68d6a5", foreground="#10231b")
        header = ttk.Frame(root, padding=16)
        header.pack(fill="x")
        ttk.Label(header, text="SENTINEL / Linux Security Guardian", font=("DejaVu Sans", 19, "bold")).pack(anchor="w")
        ttk.Label(header, text=f"Local • Read-only checks • No network scanning   |   v{VERSION}").pack(anchor="w", pady=6)
        ttk.Label(header, text=visual("نگهبان امنیت لینوکس — بررسی محلی، بدون تغییر خودکار تنظیمات")).pack(anchor="e")
        self.status = tk.StringVar(value=visual("آماده؛ هنوز هیچ بررسی انجام نشده است."))
        ttk.Label(header, textvariable=self.status, justify="right").pack(anchor="e", pady=5)
        body = ttk.Frame(root, padding=(14, 0))
        body.pack(fill="both", expand=True)
        rail = ttk.Frame(body)
        rail.pack(side="left", fill="y", padx=(0, 12))
        for label, action in (("بررسی امنیت سیستم", lambda: self.start("system")),
                              ("انتخاب پوشه", self.choose_folder),
                              ("ثبت خط مبنای فایل‌ها", self.baseline),
                              ("مقایسه با خط مبنا", self.compare),
                              ("ذخیرهٔ گزارش JSON", self.export),
                              ("کپی گزارش متنی اصلی", self.copy_report)):
            button = ttk.Button(rail, text=visual(label), command=action)
            button.pack(fill="x", pady=4)
            self.buttons.append(button)
        self.cancel_button = ttk.Button(rail, text=visual("لغو بررسی"), command=self.cancel, state="disabled")
        self.cancel_button.pack(fill="x", pady=12)
        self.selected = tk.StringVar(value=visual("پوشه‌ای انتخاب نشده"))
        ttk.Label(rail, textvariable=self.selected, justify="right").pack(fill="x", pady=8)
        tabs = ttk.Notebook(body)
        tabs.pack(side="left", fill="both", expand=True)
        self.overview = self.text_tab(tabs, "گزارش و راهنمای رفع")
        ports_frame = ttk.Frame(tabs)
        tabs.add(ports_frame, text=visual("پورت‌ها"))
        self.ports = ttk.Treeview(ports_frame, columns=("protocol", "local", "scope", "process"), show="headings")
        for key, title, width in (("protocol", "نوع", 65), ("local", "آدرس محلی", 200),
                                  ("scope", "محدوده", 95), ("process", "پردازش قابل مشاهده", 340)):
            self.ports.heading(key, text=visual(title))
            self.ports.column(key, width=width, minwidth=60, stretch=key == "process")
        vertical = ttk.Scrollbar(ports_frame, orient="vertical", command=self.ports.yview)
        vertical.pack(side="right", fill="y")
        horizontal = ttk.Scrollbar(ports_frame, orient="horizontal", command=self.ports.xview)
        horizontal.pack(side="bottom", fill="x")
        self.ports.configure(yscrollcommand=vertical.set, xscrollcommand=horizontal.set)
        self.ports.pack(fill="both", expand=True)
        self.changes = self.text_tab(tabs, "تغییر فایل‌ها")
        self.raw = self.text_tab(tabs, "جزئیات گزارش")
        self.progress = ttk.Progressbar(root, mode="indeterminate")
        self.progress.pack(fill="x", padx=14, pady=(8, 3))
        ttk.Label(root, text=visual("نامشخص به معنی امن نیست؛ این ابزار آنتی‌ویروس یا تضمین کشف نفوذ نیست."),
                  justify="right").pack(anchor="e", padx=14, pady=(3, 12))
        self.put(self.overview, "برای شروع «بررسی امنیت سیستم» را بزن.\nهیچ بسته‌ای نصب و هیچ تنظیمی تغییر نمی‌کند.\nبررسی پورت‌های محلی، UFW و SSH بدون sudo انجام می‌شود.\nبعضی وضعیت‌ها به دلیل محدودیت دسترسی نامشخص می‌مانند.\n\nبرای تشخیص تغییر فایل‌ها: پوشه را انتخاب و خط مبنا ثبت کن؛ در آینده مقایسه را بزن.\nاین نسخه پایش دائمی یا هشدار پس‌زمینه ندارد.")
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.after_id = root.after(100, self.poll)

    @staticmethod
    def text_tab(tabs, label):
        frame = ttk.Frame(tabs)
        tabs.add(frame, text=visual(label))
        text = scrolledtext.ScrolledText(frame, bg="#0a1118", fg="#d7e7e0", font=("DejaVu Sans", 10),
                                        wrap="none", state="disabled", relief="flat")
        text.pack(fill="both", expand=True)
        horizontal = ttk.Scrollbar(frame, orient="horizontal", command=text.xview)
        horizontal.pack(fill="x")
        text.configure(xscrollcommand=horizontal.set)
        text.tag_configure("rtl", justify="right")
        text.tag_configure("ltr", justify="left")
        return text

    @staticmethod
    def put(widget, text):
        widget.configure(state="normal")
        widget.delete("1.0", "end")
        # Tk 8.6 must not reorder/wrap already-visual strings a second time.
        for line, rtl in visual_lines(text, columns=66):
            widget.insert("end", line + "\n", "rtl" if rtl else "ltr")
        widget.configure(state="disabled")

    def set_busy(self, value):
        self.busy = value
        for button in self.buttons:
            button.configure(state="disabled" if value else "normal")
        self.cancel_button.configure(state="normal" if value else "disabled")
        if value:
            self.progress.start(12)
        else:
            self.progress.stop()

    def choose_folder(self):
        name = filedialog.askdirectory(parent=self.root, title="انتخاب پوشه برای خط مبنا", mustexist=True)
        if name:
            self.folder = name
            self.selected.set(visual("پوشه انتخاب شد"))
            self.put(self.changes, "پوشهٔ انتخابی:\n" + name + "\n\nثبت خط مبنا محتوای فایل‌ها را ذخیره نمی‌کند؛ فقط نام، هش و متادیتا ذخیره می‌شود.\nپوشه‌های .git، node_modules، .venv، __pycache__ و .cache رد می‌شوند.\nفایل‌های symlink و غیرمعمول دنبال نمی‌شوند.")

    def baseline(self):
        if not self.folder:
            DIALOGS.showinfo("انتخاب پوشه", "ابتدا پوشهٔ کوچک و مورد اعتماد انتخاب کن.", parent=self.root)
            return
        if DIALOGS.askyesno("ثبت خط مبنا", "وضعیت فعلی فایل‌ها مرجع می‌شود؛ این کار پاک‌بودن فایل‌ها را ثابت نمی‌کند.\nخط مبنای قبلی، اگر وجود داشته باشد، جایگزین می‌شود. فقط یک پوشه در هر زمان پشتیبانی می‌شود.\n\n" + self.folder + "\n\nادامه می‌دهی؟", parent=self.root):
            self.start("baseline")

    def compare(self):
        if not self.guardian.baseline_path.exists():
            DIALOGS.showinfo("خط مبنا موجود نیست", "ابتدا پوشه را انتخاب و خط مبنا ثبت کن.", parent=self.root)
            return
        try:
            data = validate_baseline(read_json(self.guardian.baseline_path))
            if DIALOGS.askyesno("مقایسهٔ فایل‌ها", "مقایسه با پوشهٔ ثبت‌شده در خط مبنا انجام می‌شود، نه لزوماً آخرین پوشهٔ انتخابی:\n" + data["root"] + "\n\nخط مبنا تغییر نمی‌کند. ادامه؟", parent=self.root):
                self.start("compare")
        except (OSError, GuardianError) as error:
            DIALOGS.showerror("خط مبنا قابل خواندن نیست", str(error), parent=self.root)

    def start(self, action):
        if self.busy:
            return
        self.guardian.cancel.clear()
        self.set_busy(True)
        self.status.set(visual("در حال بررسی؛ نتیجه هنوز آماده نیست."))
        threading.Thread(target=self.worker, args=(action,), daemon=True).start()

    def worker(self, action):
        try:
            if action == "system":
                result = inspect_system(self.guardian.cancel)
            elif action == "baseline":
                result = self.guardian.create_baseline(self.folder)
            elif action == "compare":
                result = self.guardian.compare_baseline()
            else:
                raise GuardianError("عملیات ناشناخته")
            try:
                self.guardian.save_report(result)
            except (OSError, GuardianError) as error:
                # A baseline may already have been committed successfully.
                raise GuardianError("عملیات اصلی تمام شد، اما ذخیرهٔ آخرین گزارش شکست خورد. اگر خط مبنا ثبت کرده‌ای، ممکن است ثبت شده باشد؛ مقایسه را بررسی کن. " + str(error)) from error
            self.events.put(("done", result))
        except Exception as error:
            self.events.put(("error", (isinstance(error, Cancelled), str(error))))

    def poll(self):
        try:
            while True:
                kind, value = self.events.get_nowait()
                self.set_busy(False)
                if kind == "done":
                    self.last_report = value
                    self.render(value)
                    self.status.set(visual("بررسی تمام شد؛ زمان و محدودیت‌های گزارش را ببین."))
                else:
                    cancelled, detail = value
                    self.last_report = None
                    self.ports.delete(*self.ports.get_children())
                    self.put(self.overview, "عملیات جدید کامل نشد؛ نتایج قبلی به‌روز نیستند.\n" + detail)
                    self.put(self.changes, "عملیات جدید کامل نشد؛ گزارش قبلی کنار گذاشته شد.")
                    self.put(self.raw, "گزارش جدیدی ساخته نشد.\n" + detail)
                    self.status.set(visual("لغو شد؛ نتیجهٔ قبلی به‌روز نیست." if cancelled else "خطا؛ نتیجهٔ قبلی به‌روز نیست."))
                    DIALOGS.showwarning("لغو" if cancelled else "بررسی کامل نشد", detail, parent=self.root)
        except queue.Empty:
            pass
        self.after_id = self.root.after(100, self.poll)

    def render(self, result):
        self.ports.delete(*self.ports.get_children())
        self.put(self.raw, json.dumps(result, ensure_ascii=False, indent=2))
        if result["kind"] == "system":
            self.put(self.changes, "این بررسی مربوط به پورت‌ها، UFW و SSH است؛ مقایسهٔ فایل انجام نشده است.")
            lines = ["گزارش بررسی محلی", result["timestamp_utc"],
                     "بدون اسکن شبکه؛ بدون تغییر تنظیمات؛ این فهرست امتیاز امنیتی نیست.", ""]
            for item in result["findings"]:
                lines.extend([item["check"] + " — " + STATUS[item["status"]], item["evidence"], item["advice"], ""])
            self.put(self.overview, "\n".join(lines))
            self.ports.delete(*self.ports.get_children())
            for port in result["ports"]:
                self.ports.insert("", "end", values=tuple(visual(port[key]) for key in ("protocol", "local", "scope", "process")))
        else:
            coverage = result["coverage"]
            lines = ["گزارش فایل‌ها", result["timestamp_utc"], result["root"],
                     f"Regular files: {coverage['file_count']} | Bytes hashed: {coverage['bytes_hashed']}",
                     "فایل‌های ردشده مطابق سیاست نیز در جزئیات گزارش ثبت شده‌اند.", ""]
            if result["kind"] == "baseline":
                lines.append("خط مبنا ذخیره شد؛ پاک‌بودن فایل‌ها را ثابت نمی‌کند. برای بررسی بعدی «مقایسه با خط مبنا» را بزن.")
            else:
                changes = result["changes"]
                for key, title in (("added", "اضافه‌شده"), ("removed", "حذف‌شده یا دیگر فایل معمولی نیست"),
                                    ("content_changed", "تغییر محتوا"), ("metadata_changed", "تغییر مجوز یا مالکیت")):
                    lines.extend([title + f" ({len(changes[key])})", *changes[key], ""])
                lines.append("پوشش فایل‌های ردشده تغییر کرده است." if changes["coverage_changed"] else "فهرست موارد ردشده تغییر نکرده است.")
                lines.append("تغییر به معنی بدافزار نیست؛ نبود تغییر هم امنیت را ثابت نمی‌کند. خط مبنا به‌روزرسانی نشد.")
            self.put(self.changes, "\n".join(lines))
            self.put(self.overview, "گزارش فایل‌ها آماده است؛ زبانهٔ تغییر فایل‌ها را ببین.\n" + result["timestamp_utc"])

    def export(self):
        if not self.last_report:
            DIALOGS.showinfo("گزارش موجود نیست", "ابتدا یک بررسی موفق اجرا کن.", parent=self.root)
            return
        name = filedialog.asksaveasfilename(parent=self.root, title="ذخیرهٔ گزارش خصوصی", defaultextension=".json",
                                          initialfile="linux-security-report.json", filetypes=[("JSON", "*.json")])
        if name:
            try:
                # Do not let an export overwrite the app's baseline or lock.
                target = Path(name).parent.resolve() / Path(name).name
                if target.is_relative_to(self.guardian.state):
                    raise GuardianError("برای خروجی، مقصدی بیرون از پوشهٔ دادهٔ خود نگهبان انتخاب کن.")
                atomic_json(target, self.last_report)
                DIALOGS.showinfo("ذخیره شد", "گزارش شامل مسیرها، نام پردازش‌ها و تنظیمات شبکه است؛ قبل از اشتراک بررسی کن.", parent=self.root)
            except (OSError, GuardianError) as error:
                DIALOGS.showerror("ذخیره نشد", str(error), parent=self.root)

    def copy_report(self):
        if self.last_report and DIALOGS.askyesno("کپی گزارش", "گزارش شامل اطلاعات خصوصی سیستم است. متن اصلی با فارسی معمولی در کلیپ‌بورد کپی شود؟", parent=self.root):
            self.root.clipboard_clear()
            self.root.clipboard_append(json.dumps(self.last_report, ensure_ascii=False, indent=2))

    def cancel(self):
        self.guardian.cancel.set()
        self.status.set(visual("درخواست لغو ثبت شد؛ پایان خواندن یا فرمان جاری را منتظر بمان."))

    def close(self):
        if self.busy:
            self.cancel()
            DIALOGS.showinfo("در حال بررسی", "لغو درخواست شد؛ بعد از پایان عملیات پنجره را ببند.", parent=self.root)
            return
        self.root.after_cancel(self.after_id)
        self.guardian.release()
        self.root.destroy()


def main():
    if sys.platform != "linux" or os.geteuid() == 0:
        print("Run as your normal Mint user, without sudo.", file=sys.stderr)
        return 1
    root = tk.Tk()
    try:
        App(root)
        root.mainloop()
    except Exception as error:
        DIALOGS.showerror("Linux Security Guardian", str(error), parent=root)
        root.destroy()
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
