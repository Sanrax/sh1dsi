"""Install a matching sh1dsi ROM and locally converted game data."""
import argparse
from pathlib import Path
import queue
import shutil
import subprocess
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from installer import build_meta, drives, theme
from installer.install import ROOT, Cancelled, check_target, install, validate_cue


def notices():
    licenses = ROOT / "installer/licenses"

    def read(name):
        return (licenses / name).read_text(encoding="utf-8")

    return {
        "sh1dsi": "sh1dsi • GPL-3.0-only\n\n" + (ROOT / "LICENSE").read_text(encoding="utf-8"),
        "FFmpeg": (f"FFmpeg {build_meta.FFMPEG_VERSION} • LGPL-2.1-or-later\n"
                   f"{build_meta.FFMPEG_SOURCE_URL}\n\n./configure "
                   + " ".join(build_meta.FFMPEG_CONFIGURE_FLAGS)
                   + "\n\n" + read("COPYING.LGPLv2.1")),
        "LZ4": ("LZ4 • BSD-2-Clause\n\n" + read("LZ4_LICENSE")
                + "\n\nPython bindings • BSD-3-Clause\n\n" + read("PYTHON_LZ4_LICENSE")),
        "sv-ttk": read("SV_TTK_LICENSE"),
    }


class Wizard:
    def __init__(self, root, rom):
        self.root, self.rom = root, rom
        root.title("SH1DSi Installer")
        root.resizable(False, False)
        self.scale, self.colors = theme.apply(root)
        root.geometry(f"{self.px(580)}x{self.px(420)}")
        root.protocol("WM_DELETE_WINDOW", self.cancel)
        self.icon = tk.PhotoImage(file=ROOT / "assets/launcher-icon.png")
        self.sidebar = tk.PhotoImage(file=ROOT / "assets/installer_sidebar.png")
        root.iconphoto(True, self.icon)
        if self.scale > 1:
            self.sidebar = self.scale_image(self.sidebar)
            self.icon = self.scale_image(self.icon)
        self.cue = tk.StringVar()
        self.destination = tk.StringVar()
        self.target = self.folder_path = None
        self.busy = False
        self.messages = queue.Queue()
        self.cancelled = threading.Event()
        self.body = ttk.Frame(root, height=self.px(360))
        self.body.pack(fill="x")
        self.body.pack_propagate(False)
        ttk.Separator(root).pack(fill="x")
        nav = ttk.Frame(root, padding=(self.px(16), 0))
        nav.pack(fill="both", expand=True)
        self.close = ttk.Button(nav, text="Cancel", command=self.cancel)
        self.close.pack(side="right", padx=(self.px(14), 0))
        self.next = ttk.Button(nav, style="Accent.TButton", command=self.advance)
        self.next.pack(side="right")
        self.back = ttk.Button(nav, text="< Back", command=lambda: self.show(self.page - 1))
        self.back.pack(side="right", padx=self.px(6))
        self.step = ttk.Label(nav, foreground=self.colors["muted_fg"])
        self.step.pack(side="left")
        self.show(0)

    def px(self, value):
        return round(value * self.scale)

    def scale_image(self, image):
        # Map each pixel boundary through px() so custom DPI matches the layout.
        width, height = image.width(), image.height()
        columns = tk.PhotoImage(width=self.px(width), height=height)
        for x in range(width):
            columns.copy_replace(image, from_coords=(x, 0, x + 1, height),
                                 to=(self.px(x), 0, self.px(x + 1), height))
        scaled = tk.PhotoImage(width=columns.width(), height=self.px(height))
        for y in range(height):
            scaled.copy_replace(columns, from_coords=(0, y, columns.width(), y + 1),
                                to=(0, self.px(y), columns.width(), self.px(y + 1)))
        return scaled

    def show(self, page):
        self.page = page
        for widget in self.body.winfo_children():
            widget.destroy()
        self.step.configure(text=f"Step {page+1} of 5")
        self.back.configure(state="normal" if page in (1, 2) else "disabled")
        self.close.configure(state="disabled" if page == 4 else "normal")
        self.next.configure(text=("Next >", "Next >", "Install", "Install", "Finish")[page],
                            state="disabled" if page in (2, 3) else "normal")
        (self.welcome, self.licenses, self.select, self.installing, self.finish)[page]()

    def advance(self):
        if self.page == 4:
            self.root.destroy()
        elif self.page == 2:
            self.start()
        else:
            self.show(self.page + 1)

    def cancel(self):
        if self.busy:
            self.cancelled.set()
            self.close.configure(state="disabled")
            self.status.configure(text="Cancelling after the current operation…")
        else:
            self.root.destroy()

    def welcome(self):
        sidebar = tk.Label(self.body, image=self.sidebar, bg=self.colors["sidebar_bg"],
                           bd=0, highlightthickness=0, padx=0, pady=0)
        sidebar.pack(side="left", fill="y")
        panel = ttk.Frame(self.body, padding=self.px(26))
        panel.pack(fill="both", expand=True)
        title = ttk.Label(panel, text="Welcome to the\nSH1DSi Installer",
                          font=("TkDefaultFont", -self.px(24), "bold"))
        title.pack(anchor="w", pady=(self.px(15), self.px(22)))
        ttk.Label(panel, wraplength=self.px(350), justify="left",
                  text="Prepare an SD card for Silent Hill on Nintendo DSi. You’ll need your own USA 1.1 "
                       "PlayStation disc image in BIN/CUE format.\n\n"
                       "The installer writes sh1dsi.nds and the sh1dsi/ data folder. "
                       "Your disc image stays on this computer.").pack(anchor="w")
        version = f"SH1DSi Build {build_meta.BUILD_ID}" if build_meta.BUILD_ID else "Development build"
        if self.rom:
            version += "  •  Local ROM"
        ttk.Label(panel, text=version, foreground=self.colors["muted_fg"]).pack(anchor="w", side="bottom")

    def header(self, title):
        bg = self.colors["header_bg"]
        strip = tk.Frame(self.body, bg=bg, padx=self.px(20), pady=self.px(12))
        strip.pack(fill="x")
        tk.Label(strip, bg=bg, image=self.icon).pack(side="right")
        tk.Label(strip, text=title, bg=bg, fg=self.colors["text_fg"],
                 font=("TkDefaultFont", -self.px(18), "bold")).pack(side="left")
        ttk.Separator(self.body).pack(fill="x")
        panel = ttk.Frame(self.body, padding=self.px(18))
        panel.pack(fill="both", expand=True)
        return panel

    def text_box(self, panel):
        box = tk.Text(panel, wrap="word", font="SunValleyBodyFont", padx=10, pady=8,
                      bg=self.colors["text_bg"], fg=self.colors["text_fg"], bd=0,
                      highlightthickness=0, state="disabled", height=1, width=1)
        scroll = ttk.Scrollbar(panel, command=box.yview)
        box.configure(yscrollcommand=scroll.set)
        scroll.pack(side="right", fill="y")
        box.pack(fill="both", expand=True)
        return box

    def licenses(self):
        panel = self.header("Licenses and notices")
        tabs = ttk.Notebook(panel)
        tabs.pack(expand=True, fill="both")
        for name, text in notices().items():
            tab = ttk.Frame(tabs)
            tabs.add(tab, text=name)
            box = self.text_box(tab)
            box.configure(state="normal")
            box.insert("1.0", text)
            box.configure(state="disabled")

    def select(self):
        panel = self.header("Source and destination")
        panel.columnconfigure(0, weight=1)
        ttk.Label(panel, text="PlayStation disc image (.cue)").grid(row=0, column=0, sticky="w")
        gap = self.px(6)
        ttk.Entry(panel, textvariable=self.cue, state="readonly").grid(row=1, column=0, sticky="ew", pady=gap)
        ttk.Button(panel, text="Browse…", command=self.browse).grid(row=1, column=1, padx=(gap, 0))
        ttk.Label(panel, text="Removable drive or folder").grid(row=2, column=0, sticky="w", pady=(gap, 0))
        self.combo = ttk.Combobox(panel, textvariable=self.destination, state="readonly")
        self.combo.grid(row=3, column=0, sticky="ew", pady=gap)
        self.combo.bind("<<ComboboxSelected>>", lambda _: self.validate())
        ttk.Button(panel, text="Refresh", command=self.refresh).grid(row=3, column=1, padx=(gap, 0))
        ttk.Button(panel, text="Choose folder…", command=self.folder).grid(row=4, column=0, sticky="w")
        self.hint = ttk.Label(panel, wraplength=self.px(525), foreground=self.colors["muted_fg"])
        self.hint.grid(row=5, column=0, columnspan=2, sticky="w", pady=(self.px(14), 0))
        self.refresh()

    def browse(self):
        path = filedialog.askopenfilename(title="Select your USA 1.1 disc image",
                                          filetypes=[("CUE sheets", "*.cue *.CUE"), ("All files", "*")])
        if path:
            self.cue.set(path)
            self.validate()

    def refresh(self):
        self.choices = drives.removable()
        self.combo.configure(values=list(self.choices))
        if self.destination.get() not in self.choices:
            self.destination.set(str(self.folder_path or ""))
        self.validate()

    def folder(self):
        path = filedialog.askdirectory(title="Choose an SD card or installation folder", mustexist=True)
        if path:
            self.folder_path = Path(path).resolve()
            self.destination.set(str(self.folder_path))
            self.validate()

    def validate(self):
        self.next.configure(state="disabled")
        try:
            validate_cue(Path(self.cue.get()))
            selection = self.destination.get()
            if not selection:
                raise ValueError("Select a drive or choose a folder with at least 250 MB free.")
            if selection in self.choices and not self.choices[selection].is_mount():
                raise ValueError("Drive disconnected. Refresh the list and select your card again.")
            self.target = self.choices.get(selection, Path(selection)).resolve(strict=True)
            self.overwrite = check_target(self.target)
            free = shutil.disk_usage(self.target).free
            if free < 250_000_000:
                raise ValueError("Insufficient space. Choose a destination with at least 250 MB free.")
        except (OSError, ValueError) as error:
            self.hint.configure(text=str(error))
            return False
        self.combo.xview_moveto(1)
        self.hint.configure(text="Existing installation found. Saves will be kept." if self.overwrite
                            else f"{free / 1e9:.1f} GB free. Ready to install.")
        self.next.configure(state="normal")
        return True

    def start(self):
        if not self.validate():
            return
        if self.overwrite and not messagebox.askyesno(
                "Replace installation?", f"Replace game data and sh1dsi.nds in {self.target}?\n\n"
                "Saves and unrelated files will be kept.", default="no"):
            return
        if sys.platform == "darwin" and not messagebox.askyesno(
                "Clean macOS metadata?", f"After installation, dot_clean -m removes AppleDouble (._*) "
                f"metadata throughout {self.target}. Continue?", default="no"):
            return
        self.cleanup_warning = ""
        self.show(3)
        self.busy = True
        self.cancelled.clear()
        args = (Path(self.cue.get()), self.target, self.rom, self.overwrite)
        threading.Thread(target=self.worker, args=args).start()
        self.root.after(50, self.poll)

    def installing(self):
        panel = self.header("Installing SH1DSi")
        self.status = ttk.Label(panel, text="Preparing installation…")
        self.status.pack(anchor="w")
        self.bar = ttk.Progressbar(panel, maximum=100)
        self.bar.pack(fill="x", pady=self.px(12))
        self.log = self.text_box(panel)

    def worker(self, *args):
        def report(percent, status, line):
            self.messages.put((percent, status, line))
        try:
            cleaned = install(*args, self.cancelled, report)
        except Cancelled:
            report(-1, "Installation cancelled", "No new installation was committed.")
        except Exception as error:
            report(-1, "Installation failed", f"{type(error).__name__}: {error}")
        else:
            report(100, "Installation complete", cleaned)

    def poll(self):
        while True:
            try:
                percent, status, line = self.messages.get_nowait()
            except queue.Empty:
                self.root.after(50, self.poll)
                return
            if percent == 100:
                self.busy = False
                self.cleaned = line
                self.show(4)
                return
            if not self.cancelled.is_set() or percent < 0:
                self.status.configure(text=status)
            if percent == 98:
                self.cleanup_warning = line
            self.log.configure(state="normal")
            self.log.insert("end", line + "\n")
            self.log.see("end")
            self.log.configure(state="disabled")
            if percent < 0:
                self.busy = False
                self.close.configure(state="normal")
                self.back.configure(state="normal")
                return
            self.bar.configure(value=percent)
            if percent >= 94:
                self.close.configure(state="disabled")

    def finish(self):
        panel = self.header("Installation complete")
        text = "Verified sh1dsi/ and sh1dsi.nds in the following location.\n\n" + str(self.target)
        if self.cleaned is not None:
            text += ("\n\nRemoved macOS metadata." if self.cleaned else
                     "\n\nmacOS metadata cleanup reported a warning. Some ._* files may remain.\n"
                     + self.cleanup_warning[:180])
        text += "\n\nSafely eject your SD card before removing it."
        ttk.Label(panel, text=text, wraplength=self.px(525), justify="left").pack(anchor="w")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, help="use a local ROM instead of downloading the release")
    parser.add_argument("--check", action="store_true", help="check packaged resources and exit")
    args = parser.parse_args()
    theme.enable_dpi()
    root = tk.Tk()
    wizard = Wizard(root, args.rom)
    if args.check:
        from movie import ffmpeg_path, lz4_compressor
        wizard.show(1)
        root.update()
        lz4_compressor(4)(b"test")
        subprocess.run([ffmpeg_path(), "-version"], check=True,
                       creationflags=subprocess.CREATE_NO_WINDOW if sys.platform == "win32" else 0)
        root.destroy()
    else:
        root.mainloop()


if __name__ == "__main__":
    main()
