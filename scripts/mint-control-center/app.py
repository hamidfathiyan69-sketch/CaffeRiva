#!/usr/bin/env python3
"""Native, local-only Mint setup panel. No HTTP listener and no model/API key."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import queue
import re
import shutil
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, scrolledtext, ttk
from tkinter import font as tkfont
import webbrowser

from core import ACTIONS, VERSION, Cancelled, OperationError, Workbench, set_autostart
from rtl import visual, visual_lines, VisualDialogs

dialogs = VisualDialogs(messagebox)


class VisualStringVar(tk.StringVar):
    """Only UI labels use this; underlying backend strings stay logical UTF-8."""
    def __init__(self, *args, value="", columns=80, **kwargs):
        self.columns = columns
        super().__init__(*args, value=visual(value, columns), **kwargs)

    def set(self, value):
        super().set(visual(value, self.columns))


class App:
    def __init__(self, root, backend=None):
        self.root = root
        self.events = queue.Queue()
        self.busy = False
        self.buttons = []
        self.backend = backend or Workbench(emit=lambda text: self.events.put(("log", text)))
        self.backend.acquire()
        root.title("CaffeRiva • FORGE Control Center")
        root.geometry("1080x760")
        root.minsize(880, 650)
        root.configure(bg="#101820")
        style = ttk.Style(root)
        style.theme_use("clam")
        style.configure("TFrame", background="#101820")
        style.configure("TLabel", background="#101820", foreground="#dce5ed", font=("DejaVu Sans", 10))
        style.configure("TButton", font=("DejaVu Sans", 10), padding=7)
        style.configure("Accent.TButton", background="#68d6a5", foreground="#10231b", font=("DejaVu Sans", 11, "bold"))
        style.configure("TCheckbutton", background="#101820", foreground="#dce5ed")
        style.configure("Horizontal.TProgressbar", background="#68d6a5", troughcolor="#26333f")

        header = ttk.Frame(root, padding=(20, 16))
        header.pack(fill="x")
        ttk.Label(header, text="FORGE / CaffeRiva", font=("DejaVu Sans", 22, "bold")).pack(anchor="w")
        ttk.Label(header, text="Local setup • Measured steps • Explicit approval   |   v" + VERSION).pack(anchor="w", pady=(4, 8))
        ttk.Label(header, text=str(self.backend.project), foreground="#86dcb8").pack(anchor="w")
        self.status = VisualStringVar(value="آماده — هیچ نصبی بدون تأیید شروع نمی‌شود")
        ttk.Label(header, textvariable=self.status, wraplength=0, justify="right").pack(anchor="e", pady=(10, 0))

        body = ttk.Frame(root, padding=(16, 0, 16, 0))
        body.pack(fill="both", expand=True)
        rail = ttk.Frame(body)
        rail.pack(side="left", fill="y", padx=(0, 14))
        right = ttk.Frame(body)
        right.pack(side="left", fill="both", expand=True)
        for key in ("prepare", "inspect", "tools", "node", "dependencies", "build", "test", "audit", "cache", "git", "start"):
            button = ttk.Button(rail, text=visual(ACTIONS[key][0]), command=lambda action=key: self.request(action),
                                style="Accent.TButton" if key == "prepare" else "TButton")
            button.pack(fill="x", pady=3)
            self.buttons.append(button)
        self.stop_button = ttk.Button(rail, text=visual("توقف سایتِ همین پنل"), command=self.stop_server)
        self.stop_button.pack(fill="x", pady=3)
        self.buttons.append(self.stop_button)

        self.summary = VisualStringVar(columns=60, value="فضای C و E از داخل مهمان قابل مشاهده نیست؛ جداگانه در ویندوز بررسی کن.")
        ttk.Label(right, textvariable=self.summary, wraplength=0, justify="right").pack(fill="x", pady=(4, 8))
        self.progress = ttk.Progressbar(right, mode="determinate", maximum=5)
        self.progress.pack(fill="x", pady=(0, 10))
        self.output = scrolledtext.ScrolledText(right, bg="#0a1118", fg="#d7e7e0", insertbackground="white",
                                               font=("DejaVu Sans Mono", 10), relief="flat", wrap="none", state="disabled")
        self.output.pack(fill="both", expand=True)
        self.output.tag_configure("rtl", justify="right", font=("DejaVu Sans", 10))
        self.output.tag_configure("ltr", justify="left")
        self.log_font = tkfont.Font(family="DejaVu Sans", size=10)
        horizontal = ttk.Scrollbar(right, orient="horizontal", command=self.output.xview)
        horizontal.pack(fill="x")
        self.output.configure(xscrollcommand=horizontal.set)
        self.append("این پنل یک ابزار محلی است، نه عامل هوش مصنوعی و نه دسترسی نامحدود.\nنصب سیستمی با پنجرهٔ احراز هویت Mint انجام می‌شود. رمز را اینجا وارد نکن.\n")

        footer = ttk.Frame(root, padding=(16, 12))
        footer.pack(fill="x")
        self.cancel_button = ttk.Button(footer, text=visual("لغو در مرز امن"), command=self.cancel, state="disabled")
        self.cancel_button.pack(side="left", padx=(0, 8))
        for title, command in (("ذخیرهٔ گزارش", self.export), ("پوشهٔ گزارش‌ها", self.logs), ("پوشهٔ پروژه", self.project_folder)):
            button = ttk.Button(footer, text=visual(title), command=command)
            button.pack(side="left", padx=3)
            self.buttons.append(button)
        self.autostart = tk.BooleanVar(value=(Path.home() / ".config/autostart/cafferiva-control-center.desktop").is_file())
        self.autostart_button = ttk.Checkbutton(footer, text=visual("بازشدن پنل هنگام ورود"), variable=self.autostart, command=self.toggle_autostart)
        self.autostart_button.pack(side="right", padx=5)
        self.buttons.append(self.autostart_button)
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.after(100, self.poll)

    def append(self, text):
        self.output.configure(state="normal")
        # Wrap logical Persian before shaping; Tk must not wrap visual strings
        # again. Long Latin command lines stay unchanged, with horizontal scroll.
        width = self.output.winfo_width()
        columns = max(20, (width - 36) // max(1, self.log_font.measure("W"))) if width > 100 else 65
        for line, rtl in visual_lines(text.rstrip("\n"), columns=columns):
            self.output.insert("end", line + "\n", "rtl" if rtl else "ltr")
        lines = int(self.output.index("end-1c").split(".")[0])
        if lines > 1400:
            self.output.delete("1.0", f"{lines - 1200}.0")
        self.output.see("end")
        self.output.configure(state="disabled")

    def set_busy(self, value):
        self.busy = value
        for button in self.buttons:
            button.configure(state="disabled" if value else "normal")
        self.cancel_button.configure(state="normal" if value else "disabled")

    def request(self, action):
        if self.busy:
            return
        title, detail = ACTIONS[action]
        if action != "inspect" and not dialogs.askyesno(title, detail + "\n\nمسیر: " + str(self.backend.project) + "\n\nفقط روی پروژهٔ مورد اعتماد ادامه بده. اجرای این عملیات را تأیید می‌کنی؟", parent=self.root):
            return
        self.backend.runner.cancel.clear()
        self.set_busy(True)
        self.progress["value"] = 0
        self.status.set("در حال اجرا: " + title)
        threading.Thread(target=self.worker, args=(action,), daemon=True).start()

    def worker(self, action):
        try:
            detail = self.backend.perform(action)
            info = self.backend.info()
            self.events.put(("done", (action, detail, info)))
        except Exception as error:
            self.backend.runner.write(str(error))
            self.events.put(("failed", (isinstance(error, Cancelled), str(error))))

    def poll(self):
        try:
            while True:
                kind, value = self.events.get_nowait()
                if kind == "log":
                    self.append(value)
                    match = re.search(r"=== ([1-5])/5", value)
                    if match:
                        self.progress["value"] = int(match.group(1)) - 1
                        self.status.set(value.strip("=\n "))
                elif kind == "done":
                    action, detail, info = value
                    self.set_busy(False)
                    self.progress["value"] = 5
                    self.status.set("تمام شد؛ نتیجهٔ مراحل را در گزارش ببین")
                    self.summary.set(f"Guest free: {info['guest_free_gib']} GiB   |   Python: {info['python']}\nNode/npm: {info['node_npm']}\nHost C/E free space: UNKNOWN — check Windows")
                    self.append(detail)
                    if action == "start" and dialogs.askyesno("سایت آماده است", "پاسخ HTTP موفق بود. سایت را در مرورگر Mint باز کنم؟", parent=self.root):
                        webbrowser.open("http://127.0.0.1:5173/")
                elif kind == "failed":
                    cancelled, detail = value
                    self.set_busy(False)
                    self.status.set("لغو شد؛ ادامه اجرا نشد" if cancelled else "متوقف شد — خطا، نه موفقیت")
                    dialogs.showwarning("لغو شد" if cancelled else "نیاز به بررسی", detail[-2200:], parent=self.root)
        except queue.Empty:
            pass
        self.root.after(100, self.poll)

    def cancel(self):
        self.backend.runner.cancel.set()
        self.status.set("درخواست لغو ثبت شد؛ apt/dpkg قطع اجباری نمی‌شود، تا مرز امن صبر کن")

    def stop_server(self):
        if self.busy:
            return
        if dialogs.askyesno("توقف سایت", "فقط سروری که همین پنل ساخته متوقف می‌شود. ادامه؟", parent=self.root):
            self.append(self.backend.stop_server())

    def export(self):
        try:
            source = self.backend.save_report()
        except OSError as error:
            dialogs.showerror("گزارش ساخته نشد", str(error), parent=self.root)
            return
        name = filedialog.asksaveasfilename(parent=self.root, title="گزارش را پیش از اشتراک بررسی کن", defaultextension=".json", initialfile="cafferiva-report.json", filetypes=[("JSON report", "*.json")])
        if name:
            try:
                if Path(name).resolve() == source.resolve():
                    raise OperationError("گزارش اصلی را به خودش کپی نکن؛ مقصد دیگری انتخاب کن.")
                shutil.copyfile(source, name)
                Path(name).chmod(0o600)
                dialogs.showinfo("گزارش ذخیره شد", "حذف اطلاعات حساس خودکار، بهترین تلاش است؛ پیش از ارسال گزارش آن را بررسی کن. فایل‌های .env خوانده نمی‌شوند.", parent=self.root)
            except OSError as error:
                dialogs.showerror("ذخیره نشد", str(error), parent=self.root)
            except OperationError as error:
                dialogs.showerror("ذخیره نشد", str(error), parent=self.root)

    def logs(self):
        subprocess.Popen(["xdg-open", str(self.backend.state / "logs")], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def project_folder(self):
        if self.backend.project.is_dir():
            subprocess.Popen(["xdg-open", str(self.backend.project)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        else:
            dialogs.showinfo("پروژه موجود نیست", "ابتدا ابزارها، Node و سپس پروژه/وابستگی‌ها را آماده کن.", parent=self.root)

    def toggle_autostart(self):
        enabled = self.autostart.get()
        if enabled and not dialogs.askyesno("بازشدن هنگام ورود", "فقط پنل باز می‌شود؛ هیچ نصب یا فرمان پروژه‌ای خودکار اجرا نمی‌شود. فعال شود؟", parent=self.root):
            self.autostart.set(False)
            return
        try:
            set_autostart(Path.home(), Path(__file__).resolve().parent, enabled)
        except Exception as error:
            self.autostart.set(not enabled)
            dialogs.showerror("تغییر انجام نشد", str(error), parent=self.root)

    def close(self):
        if self.busy:
            dialogs.showinfo("عملیات در حال اجراست", "ابتدا لغو را بزن و تا پایان مرحله صبر کن. پنل apt/dpkg را با بستن پنجره قطع نمی‌کند.", parent=self.root)
            return
        if self.backend.server is not None and self.backend.server.poll() is None:
            if not dialogs.askyesno("بستن پنل", "بستن پنل سرور همین پنل را هم متوقف می‌کند. فایل‌های پروژه حفظ می‌شوند. ادامه؟", parent=self.root):
                return
        self.backend.stop_server()
        self.backend.release()
        self.root.destroy()


def main():
    parser = argparse.ArgumentParser(description="Local Mint project setup panel")
    parser.add_argument("--project", type=Path)
    args = parser.parse_args()
    if sys.platform != "linux" or os.geteuid() == 0:
        print("Run as your normal Linux Mint desktop user, not root.", file=sys.stderr)
        return 1
    root = tk.Tk()
    try:
        backend = Workbench(project=args.project)
        application = App(root, backend)
        backend.runner.emit = lambda text: application.events.put(("log", text))
        root.mainloop()
    except Exception as error:
        dialogs.showerror("CaffeRiva Control Center", str(error), parent=root)
        root.destroy()
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
