#!/usr/bin/env python3
"""
olresonance_gui.py - OpenLaser Resonance: Windows app for the FYSETC PIS

Part of OpenLaser. GPLv3-or-later (see LICENSE).

Buttons for the whole workflow:
  1. Save the sweep G-code files (run them with LightBurn: File > Run GCode).
  2. Pick / test the sensor.
  3. Record X and Y while LightBurn runs the sweeps.
  4. Read the results and copy the $ lines to paste into LightBurn's console.

All the measurement code lives in olresonance.py (also usable from the
command line). Build the .exe with build_exe.bat (PyInstaller).
"""

import contextlib
import datetime
import io
import json
import os
import queue
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

import olresonance as olr

APP_NAME = "OpenLaser Resonance"
SETTINGS_PATH = os.path.join(os.environ.get("APPDATA", os.path.expanduser("~")),
                             "OpenLaser", "resonance.json")
DATA_DIR = os.path.join(os.path.expanduser("~"), "Documents", "OpenLaser", "resonance")

DEFAULTS = {
    "steps_per_mm": 78.0, "accel_x": 6000.0, "accel_y": 3000.0,
    "max_rate_x": 30000.0, "max_rate_y": 6000.0, "ring_tol": 0.05,
    "vmin": 150.0, "vmax": 400.0, "overscan": 20.0, "line_mm": 0.1, "ripple_tol": 0.01,
}
RANGE_FIELDS = (
    ("vmin", "Slowest speed, mm/s"),
    ("vmax", "Fastest speed, mm/s"),
    ("overscan", "Overscan, mm"),
    ("line_mm", "Line interval, mm"),
    ("ripple_tol", "Allowed ripple, mm"),
)
FIELDS = (
    ("steps_per_mm", "Steps per mm ($100/$101)"),
    ("accel_x", "X acceleration ($120), mm/s²"),
    ("accel_y", "Y acceleration ($121), mm/s²"),
    ("max_rate_x", "X max rate ($110), mm/min"),
    ("max_rate_y", "Y max rate ($111), mm/min"),
    ("ring_tol", "Allowed ringing, mm"),
)


def load_settings():
    s = dict(DEFAULTS)
    try:
        with open(SETTINGS_PATH) as f:
            s.update({k: float(v) for k, v in json.load(f).items() if k in DEFAULTS})
    except Exception:
        pass
    return s


def save_settings(s):
    try:
        os.makedirs(os.path.dirname(SETTINGS_PATH), exist_ok=True)
        with open(SETTINGS_PATH, "w") as f:
            json.dump(s, f, indent=2)
    except Exception:
        pass


class App:
    def __init__(self, root):
        self.root = root
        root.title(APP_NAME)
        root.minsize(760, 720)
        self.q = queue.Queue()
        self.results = {"X": None, "Y": None}
        self.rec_stop = None
        self.rec_axis = None
        self.vars = {}

        pad = dict(padx=8, pady=4)
        main = ttk.Frame(root, padding=10)
        main.pack(fill="both", expand=True)

        # --- machine settings
        f = ttk.LabelFrame(main, text="Machine settings (as in LightBurn's $$ list)")
        f.pack(fill="x", **pad)
        s = load_settings()
        for i, (key, label) in enumerate(FIELDS):
            ttk.Label(f, text=label).grid(row=i // 2, column=(i % 2) * 2, sticky="w", padx=6, pady=3)
            v = tk.StringVar(value=("%g" % s[key]))
            self.vars[key] = v
            ttk.Entry(f, textvariable=v, width=10).grid(row=i // 2, column=(i % 2) * 2 + 1,
                                                       sticky="w", padx=6, pady=3)

        # --- step 1: sweep files
        f = ttk.LabelFrame(main, text="1. Sweep files: run with LightBurn File > Run GCode (not Import), laser power at zero")
        f.pack(fill="x", **pad)
        ttk.Button(f, text="Save sweep files…", command=self.save_sweeps).pack(side="left", padx=6, pady=6)
        self.sweep_lbl = ttk.Label(f, text="Writes sweep-x.gc and sweep-y.gc to a folder you choose.")
        self.sweep_lbl.pack(side="left", padx=6)

        # --- step 2: sensor
        f = ttk.LabelFrame(main, text="2. Sensor (FYSETC PIS with the OpenLaser streamer firmware)")
        f.pack(fill="x", **pad)
        self.port = tk.StringVar()
        self.port_cb = ttk.Combobox(f, textvariable=self.port, width=12, state="readonly")
        self.port_cb.pack(side="left", padx=6, pady=6)
        ttk.Button(f, text="Refresh", command=self.refresh_ports).pack(side="left", padx=4)
        ttk.Button(f, text="Test sensor", command=self.test_sensor).pack(side="left", padx=4)
        self.sensor_lbl = ttk.Label(f, text="")
        self.sensor_lbl.pack(side="left", padx=6)

        # --- step 3: measure
        f = ttk.LabelFrame(main, text="3. Measure: press Record, then LightBurn File > Run GCode with the matching sweep, "
                                      "press Stop when the head has stopped")
        f.pack(fill="x", **pad)
        self.rec_btn = {}
        self.rec_lbl = {}
        for r, axis in enumerate(("X", "Y")):
            b = ttk.Button(f, text="Record %s" % axis, width=14,
                           command=lambda a=axis: self.toggle_record(a))
            b.grid(row=r, column=0, padx=6, pady=4, sticky="w")
            self.rec_btn[axis] = b
            lbl = ttk.Label(f, text="not measured")
            lbl.grid(row=r, column=1, padx=6, sticky="w")
            self.rec_lbl[axis] = lbl
            ttk.Button(f, text="Load recording…", command=lambda a=axis: self.load_csv(a)).grid(
                row=r, column=2, padx=6, sticky="w")

        # --- raster speed range
        f = ttk.LabelFrame(main, text="4. Raster speed range: ripple at the image edge and the "
                                      "overscan needed (uses the measurements above)")
        f.pack(fill="x", **pad)
        for i, (key, label) in enumerate(RANGE_FIELDS):
            ttk.Label(f, text=label).grid(row=i // 3, column=(i % 3) * 2, sticky="w",
                                          padx=6, pady=3)
            v = tk.StringVar(value=("%g" % s[key]))
            self.vars[key] = v
            ttk.Entry(f, textvariable=v, width=8).grid(row=i // 3, column=(i % 3) * 2 + 1,
                                                      sticky="w", padx=6, pady=3)
        ttk.Button(f, text="Check speed range", command=self.check_range).grid(
            row=1, column=4, columnspan=2, padx=6, pady=3, sticky="w")

        # --- results
        f = ttk.LabelFrame(main, text="5. Results")
        f.pack(fill="both", expand=True, **pad)
        self.out = tk.Text(f, height=14, wrap="word", font=("Consolas", 9))
        self.out.pack(fill="both", expand=True, padx=6, pady=6)
        self.out.configure(state="disabled")
        g = ttk.Frame(f)
        g.pack(fill="x", padx=6, pady=(0, 6))
        ttk.Label(g, text="Paste into LightBurn's console:").pack(side="left")
        self.paste = tk.StringVar(value="")
        ttk.Entry(g, textvariable=self.paste, width=40, state="readonly").pack(side="left", padx=6)
        ttk.Button(g, text="Copy", command=self.copy_paste).pack(side="left")

        self.refresh_ports()
        root.protocol("WM_DELETE_WINDOW", self.on_close)
        root.after(100, self.poll)

    # ---------------------------------------------------------------- helpers
    def settings(self):
        s = {}
        for key, label in FIELDS + RANGE_FIELDS:
            try:
                s[key] = float(self.vars[key].get())
            except ValueError:
                raise ValueError("'%s' is not a number." % label)
            if s[key] <= 0:
                raise ValueError("'%s' must be greater than 0." % label)
        save_settings(s)
        return s

    def log(self, text):
        self.out.configure(state="normal")
        self.out.insert("end", text.rstrip() + "\n")
        self.out.see("end")
        self.out.configure(state="disabled")

    def poll(self):
        try:
            while True:
                fn, args = self.q.get_nowait()
                fn(*args)
        except queue.Empty:
            pass
        self.root.after(100, self.poll)

    def ui(self, fn, *args):
        self.q.put((fn, args))

    # ---------------------------------------------------------------- actions
    def save_sweeps(self):
        try:
            s = self.settings()
        except ValueError as e:
            messagebox.showerror(APP_NAME, str(e))
            return
        folder = filedialog.askdirectory(title="Folder for the sweep files")
        if not folder:
            return
        info = []
        for axis, accel, rate in (("X", s["accel_x"], s["max_rate_x"]),
                                  ("Y", s["accel_y"], s["max_rate_y"])):
            lines, f_lo, f_hi, t = olr.make_sweep(axis, accel, rate, s["steps_per_mm"])
            path = os.path.join(folder, "sweep-%s.gc" % axis.lower())
            with open(path, "w") as fh:
                fh.write("\n".join(lines) + "\n")
            travel = accel / (16.0 * f_lo * f_lo)
            info.append("%s: %.0f-%.0f Hz, %.0f s, needs %.0f mm free in +%s" %
                        (axis, f_lo, f_hi, t, travel + 1, axis))
        self.sweep_lbl.configure(text="Saved to %s" % folder)
        self.log("Sweep files saved to %s\n  %s\n  Before each run: $120/$121 in LightBurn must equal "
                 "the acceleration above; laser power at zero." % (folder, "\n  ".join(info)))

    def refresh_ports(self):
        try:
            from serial.tools import list_ports
            ports = list_ports.comports()
        except Exception as e:
            self.sensor_lbl.configure(text="pyserial missing: %s" % e)
            return
        names = [p.device for p in ports]
        self.port_cb["values"] = names
        pis = [p.device for p in ports if p.vid == 0x2E8A]
        if pis:
            self.port.set(pis[0])
            self.sensor_lbl.configure(text="Found sensor on %s" % pis[0])
        elif names:
            self.port.set(names[0])
            self.sensor_lbl.configure(text="No PIS found (USB 2E8A); pick its port")
        else:
            self.port.set("")
            self.sensor_lbl.configure(text="No serial ports. Plug in the sensor and press Refresh.")

    def test_sensor(self):
        port = self.port.get()
        if not port:
            return
        def work():
            try:
                import serial
                with serial.Serial(port, 115200, timeout=0.3) as sp:
                    sp.write(b"x")
                    sp.reset_input_buffer()
                    sp.write(b"i")
                    txt = sp.read(200).decode("ascii", "replace").strip()
                ok = "OLPIS" in txt and "ERROR" not in txt
                self.ui(self.sensor_lbl.configure, {"text": ("OK: " if ok else "Problem: ") + (txt or "no answer")})
            except Exception as e:
                self.ui(self.sensor_lbl.configure, {"text": "Problem: %s" % e})
        threading.Thread(target=work, daemon=True).start()

    def toggle_record(self, axis):
        if self.rec_axis is not None:
            if self.rec_axis == axis and self.rec_stop is not None:
                self.rec_stop.set()
                self.rec_btn[axis].configure(text="Stopping…", state="disabled")
            return
        try:
            s = self.settings()
        except ValueError as e:
            messagebox.showerror(APP_NAME, str(e))
            return
        port = self.port.get()
        if not port:
            messagebox.showerror(APP_NAME, "No sensor port selected.")
            return
        os.makedirs(DATA_DIR, exist_ok=True)
        path = os.path.join(DATA_DIR, "resonance-%s-%s.csv" %
                            (axis.lower(), datetime.datetime.now().strftime("%Y%m%d-%H%M%S")))
        self.rec_axis = axis
        self.rec_stop = threading.Event()
        self.rec_btn[axis].configure(text="Stop %s" % axis)
        for a in ("X", "Y"):
            if a != axis:
                self.rec_btn[a].configure(state="disabled")
        self.rec_lbl[axis].configure(text="recording… now LightBurn File > Run GCode: sweep-%s.gc" % axis.lower())

        def progress(el, n):
            self.ui(self.rec_lbl[axis].configure,
                    {"text": "recording %.0f s, %d samples — press Stop when the head has stopped" % (el, n)})

        def work():
            try:
                stats = olr.record(port, path, stop_event=self.rec_stop, progress=progress)
                self.ui(self.rec_lbl[axis].configure,
                        {"text": "recorded %.0f s (%.0f samples/s, gaps %d) → analysing…" %
                                 (stats["seconds"], stats["rate"], stats["gaps"])})
                self.analyze_file(axis, path, s)
            except Exception as e:
                self.ui(self.rec_lbl[axis].configure, {"text": "error: %s" % e})
            finally:
                self.ui(self.finish_record)

        threading.Thread(target=work, daemon=True).start()

    def finish_record(self):
        for a in ("X", "Y"):
            self.rec_btn[a].configure(text="Record %s" % a, state="normal")
        self.rec_axis = None
        self.rec_stop = None

    def load_csv(self, axis):
        path = filedialog.askopenfilename(title="Recording for %s" % axis, initialdir=DATA_DIR,
                                          filetypes=(("Recordings", "*.csv"), ("All files", "*.*")))
        if not path:
            return
        try:
            s = self.settings()
        except ValueError as e:
            messagebox.showerror(APP_NAME, str(e))
            return
        self.rec_lbl[axis].configure(text="analysing %s…" % os.path.basename(path))
        threading.Thread(target=self.analyze_file, args=(axis, path, s), daemon=True).start()

    def analyze_file(self, axis, path, s):
        buf = io.StringIO()
        try:
            with contextlib.redirect_stdout(buf):
                r = olr.analyze(path, axis, s["ring_tol"],
                                s["accel_x" if axis == "X" else "accel_y"])
        except Exception as e:
            self.ui(self.rec_lbl[axis].configure, {"text": "analysis failed: %s" % e})
            return
        self.ui(self.show_result, axis, r, buf.getvalue(), path)

    def show_result(self, axis, r, text, path):
        self.results[axis] = r
        self.log(text)
        if r is None:
            why = ("no sweep motion detected: was the sweep running, sensor fixed to the head?"
                   if "NO SWEEP MOTION" in text else "no clear resonance peak found")
            self.rec_lbl[axis].configure(text="%s (%s)" % (why, os.path.basename(path)))
        else:
            cur = float(self.vars["accel_x" if axis == "X" else "accel_y"].get())
            line = olr.paste_lines([r])[0]
            rec = int(line.split("=")[1])
            hint = "raise" if rec > cur else "lower" if rec < cur else "keep"
            weak = r.get("weak")
            self.rec_lbl[axis].configure(text="main resonance %s%.1f Hz → %s (now %d: %s)%s" %
                                         ("≥ " if r.get("lower_bound") else "", r["f0"],
                                          line, cur, hint,
                                          "  ⚠ WEAK SIGNAL: fix sensor rigidly, re-measure"
                                          if weak else ""))
            self.log("%s: %s" % (axis, r["note"]))
            name, f, vib, sm, amax = r["best_shaper"][:5]
            if not r.get("lower_bound"):
                self.log("Recommended shaper for %s (future firmware): %s at %.1f Hz" %
                         (axis, name, f))
            if weak:
                self.log("NOTE: motion only %.2f g in the swept band (expect 0.2 g or more). "
                         "The sensor is probably not rigidly fixed; treat these numbers as "
                         "unreliable." % r["band_rms_g"])
        lines = olr.paste_lines([self.results["X"], self.results["Y"]])
        self.paste.set("  ".join(lines))

    def check_range(self):
        try:
            s = self.settings()
        except ValueError as e:
            messagebox.showerror(APP_NAME, str(e))
            return
        rx, ry = self.results["X"], self.results["Y"]
        if rx is None and ry is None:
            messagebox.showinfo(APP_NAME, "Measure X and/or Y first (or Load recording…).")
            return
        if s["vmax"] < s["vmin"]:
            messagebox.showerror(APP_NAME, "Fastest speed is below the slowest speed.")
            return
        # current settings, then the suggested ones (if different)
        cur = (s["accel_x"], s["accel_y"])
        sug = tuple(round(r["accel_no_shaper"] / 100.0) * 100 if r is not None else c
                    for r, c in ((rx, cur[0]), (ry, cur[1])))
        for (ax, ay), what in ((cur, "current settings"), (sug, "suggested settings")):
            if what.startswith("suggested") and sug == cur:
                break
            self.log("\n[%s]\n" % what + olr.speed_range(
                rx, ry, ax, ay, s["vmin"], s["vmax"], s["overscan"], s["line_mm"],
                s["ripple_tol"])[1])

    def copy_paste(self):
        lines = olr.paste_lines([self.results["X"], self.results["Y"]])
        if not lines:
            messagebox.showinfo(APP_NAME, "Nothing to copy yet: measure X and/or Y first.")
            return
        self.root.clipboard_clear()
        self.root.clipboard_append("\n".join(lines))
        self.log("Copied to clipboard:\n  " + "\n  ".join(lines) +
                 "\n  Paste into LightBurn's console, one line at a time; each should answer 'ok'.")

    def on_close(self):
        if self.rec_stop is not None:
            self.rec_stop.set()
        try:
            self.settings()
        except ValueError:
            pass
        self.root.destroy()


def main():
    root = tk.Tk()
    try:
        ttk.Style().theme_use("vista")
    except tk.TclError:
        pass
    App(root)
    root.mainloop()


if __name__ == "__main__":
    main()
