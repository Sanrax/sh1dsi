"""System appearance and the colors for the wizard's plain Tk widgets."""
import ctypes
import os
import re
import subprocess
import sys
from tkinter import font

import sv_ttk

from installer import system_env


def query(*args):
    try:
        return subprocess.check_output(args, text=True, stderr=subprocess.DEVNULL,
                                       timeout=2, env=system_env()).strip().lower()
    except (OSError, subprocess.SubprocessError):
        return ""


def dark_mode():
    if sys.platform == "win32":
        import winreg
        try:
            path = r"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, path) as key:
                return winreg.QueryValueEx(key, "AppsUseLightTheme")[0] == 0
        except OSError:
            return False
    if sys.platform == "darwin":
        return query("defaults", "read", "-g", "AppleInterfaceStyle") == "dark"
    portal = query("gdbus", "call", "--session", "--dest", "org.freedesktop.portal.Desktop",
                   "--object-path", "/org/freedesktop/portal/desktop", "--method",
                   "org.freedesktop.portal.Settings.Read", "org.freedesktop.appearance", "color-scheme")
    scheme = re.search(r"uint32 ([12])\b", portal)
    if scheme:
        return scheme[1] == "1"
    setting = query("gsettings", "get", "org.gnome.desktop.interface", "color-scheme")
    if "light" in setting:
        return False
    return "dark" in setting or "dark" in os.getenv("GTK_THEME", "").lower()


def enable_dpi():
    if sys.platform == "win32":
        try:
            ctypes.windll.shcore.SetProcessDpiAwareness(1)
        except (AttributeError, OSError):
            ctypes.windll.user32.SetProcessDPIAware()


def style_file_lists(root, colors):
    """Match the classic Tk icon lists in the Linux file and directory dialogs."""
    tk = root.tk

    def on_map(event):
        canvas = str(event.widget)
        if not canvas.endswith(".contents.icons.cHull.canvas"):
            return
        icons = canvas.removesuffix(".cHull.canvas")
        if not tk.call("info", "object", "isa", "object", icons):
            return
        # Tk 8.6 hardcodes a white canvas. IconList caches the foreground
        # separately for entries added when the user changes directories.
        namespace = tk.call("info", "object", "namespace", icons)
        tk.setvar(f"{namespace}::fill", colors["text_fg"])
        tk.call(canvas, "configure", "-background", colors["text_bg"])
        tk.call(canvas, "itemconfigure", "text", "-fill", colors["text_fg"])
        # Older Tk restores black on deselection. Clear the old selection
        # with the theme color before Tk draws the new highlight.
        tk.call("oo::objdefine", icons, "method", "DrawSelection", "", """
            my variable canvas fill
            $canvas itemconfigure selectionText -fill $fill
            $canvas dtag selectionText
            next
        """)

    root.bind_class("Canvas", "<Map>", on_map, add="+")


def apply(root):
    dark = dark_mode()
    sv_ttk.set_theme("dark" if dark else "light", root=root)
    scale = 1
    if sys.platform == "win32":
        scale = max(1, root.winfo_fpixels("1i") / 96)
        for name in ("SunValleyBodyFont", "SunValleyBodyStrongFont", "SunValleyCaptionFont"):
            f = font.nametofont(name)
            f.configure(size=round(f.cget("size") * scale))
        if dark:
            # Let sv-ttk apply its colors and Tk size the window before it maps.
            def title_bar(event):
                if event.widget is root:
                    hwnd = ctypes.c_void_p(int(str(root.wm_frame()), 0))
                    enabled = ctypes.c_int(1)
                    ctypes.windll.dwmapi.DwmSetWindowAttribute(hwnd, 20, ctypes.byref(enabled), 4)
            root.bind("<Map>", title_bar, add="+")
    if dark:
        colors = dict(header_bg="#2c2c2c", sidebar_bg="#100d0c", text_bg="#191919",
                      text_fg="#f4f4f4", muted_fg="#bfbfbf")
    else:
        colors = dict(header_bg="#ffffff", sidebar_bg="#100d0c", text_bg="#ffffff",
                      text_fg="#181818", muted_fg="#565656")
    if dark and sys.platform.startswith("linux"):
        style_file_lists(root, colors)
    return scale, colors
