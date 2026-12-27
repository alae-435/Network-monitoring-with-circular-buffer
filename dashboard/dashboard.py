"""Network monitor: Tkinter front-end for the C replay engine."""

import csv
import ctypes as C
import os
import sys
import time
import tkinter as tk
from tkinter import ttk, filedialog, messagebox

HERE = os.path.dirname(os.path.abspath(__file__))
LIB_PATH = os.path.join(HERE, "replay.dll" if sys.platform == "win32" else "libreplay.so")
try:
    lib = C.CDLL(LIB_PATH)
except OSError as exc:
    tk.Tk().withdraw()
    messagebox.showerror("Engine unavailable",
                         f"Cannot load {os.path.basename(LIB_PATH)}.\n"
                         f"Build it with make run.\n\n{exc}")
    raise SystemExit(1)

lib.db_start.argtypes = [C.c_char_p, C.c_int, C.c_int, C.c_double, C.c_double]
lib.db_start.restype = C.c_int
lib.db_update.argtypes = [C.c_double]
lib.db_update.restype = C.c_int
lib.db_rates.argtypes = [C.c_double, C.c_double]
lib.db_rates.restype = C.c_int
lib.db_capacity.argtypes = [C.c_int]
lib.db_capacity.restype = C.c_int
lib.db_state.argtypes = [C.POINTER(C.c_double)]
lib.db_packet.argtypes = [C.c_int, C.c_char_p, C.c_int]
lib.db_packet.restype = C.c_int
lib.db_save.restype = C.c_int
ALGOS = ["Bubble Sort", "Insertion Sort", "Merge Sort"]

PROTOS = ["TCP", "UDP", "ICMP", "OTHER"]
COLS = ["Horodatage", "Source", "Destination", "Protocole", "Taille"]
THEMES = {
    "dark": dict(bg="#130F2E", card="#1E1845", alt="#2D2566", text="#FFFFFF",
                 muted="#B9B2F0", line="#3D347F", accent="#22D3EE"),
    "light": dict(bg="#F1EEFF", card="#FFFFFF", alt="#E6E0FF", text="#1C1650",
                  muted="#625B99", line="#D3CCF5", accent="#6D28D9"),
}
VIVID = ["#7C3AED", "#0284C7", "#E11D48", "#D97706", "#059669"]
PCOL = ["#06B6D4", "#A855F7", "#F59E0B", "#EC4899"]

root = tk.Tk()
root.title("Network Monitor")
root.geometry("1200x720")
root.minsize(960, 620)
if sys.platform == "win32":
    root.state("zoomed")
FONT = "Segoe UI" if sys.platform == "win32" else "DejaVu Sans"

state = {"theme": "dark", "started": False, "paused": False, "last": time.time(),
         "ticks": 0, "sort": None, "points": [], "loss": [], "v": [0.0] * 18}
style = ttk.Style(root)
style.theme_use("clam")


def card(parent, **grid):
    frame = ttk.Frame(parent, style="Card.TFrame", padding=12)
    if grid:
        frame.grid(**grid)
    return frame


def label(parent, text="", kind="Card", **kw):
    return ttk.Label(parent, text=text, style=f"{kind}.TLabel", **kw)


# Scrollable page
page = tk.Canvas(root, highlightthickness=0)
page_scroll = ttk.Scrollbar(root, orient="vertical", command=page.yview)
page.configure(yscrollcommand=page_scroll.set)
page_scroll.pack(side="right", fill="y")
page.pack(side="left", fill="both", expand=True)
main = ttk.Frame(page, padding=18)
window = page.create_window(0, 0, window=main, anchor="nw")
main.bind("<Configure>", lambda _e: page.configure(scrollregion=page.bbox("all")))
page.bind("<Configure>", lambda e: page.itemconfigure(window, width=e.width))


def on_wheel(event):
    # Tables and lists scroll themselves; only scroll this window's page
    widget = event.widget
    if isinstance(widget, str) or isinstance(widget, (ttk.Treeview, tk.Listbox, ttk.Combobox)):
        return
    if widget.winfo_toplevel() is root:
        up = event.num == 4 or event.delta > 0
        page.yview_scroll(-3 if up else 3, "units")


for sequence in ("<MouseWheel>", "<Button-4>", "<Button-5>"):
    root.bind_all(sequence, on_wheel)

# En-tête
top = ttk.Frame(main)
top.pack(fill="x", pady=(0, 12))
label(top, "⚡ Network Packet Monitor", "Title").pack(side="left")
theme_button = ttk.Button(top, text="Light mode")
theme_button.pack(side="right")
status = label(top, "Idle", "Sub")
status.pack(side="right", padx=16)

# Configuration : une ligne de champs, une ligne de boutons
config = card(main)
config.pack(fill="x", pady=(0, 12))
path = tk.StringVar(value="packets_5000.csv")
cap, rin, rout = tk.StringVar(value="100"), tk.StringVar(value="50"), tk.StringVar(value="40")

fields = ttk.Frame(config, style="Card.TFrame")
fields.pack(fill="x")
fields.columnconfigure(0, weight=1)
label(fields, "CSV file", "Muted").grid(row=0, column=0, sticky="w")
ttk.Entry(fields, textvariable=path).grid(row=1, column=0, sticky="ew")

def choose_csv():
    selected = filedialog.askopenfilename(filetypes=[("CSV", "*.csv"), ("All files", "*.*")])
    if selected:
        path.set(selected)


ttk.Button(fields, text="Browse…", command=choose_csv).grid(row=1, column=1, padx=(6, 18))
for col, (text, var) in enumerate((("Capacity", cap), ("Arrivals / s", rin), ("Removals / s", rout)), 2):
    label(fields, text, "Muted").grid(row=0, column=col, sticky="w")
    ttk.Entry(fields, textvariable=var, width=10).grid(row=1, column=col, padx=(0, 12))
label(fields, "When buffer is full", "Muted").grid(row=0, column=5, sticky="w")
policy = ttk.Combobox(fields, values=["REJECT", "OVERWRITE"], width=14, state="readonly")
policy.current(1)
policy.grid(row=1, column=5)

def start():
    try:
        ok = lib.db_start(path.get().encode(), int(cap.get()), policy.current(),
                          float(rin.get()), float(rout.get()))
    except (ValueError, OverflowError):
        ok = 0
    state.update(started=bool(ok), paused=False, ticks=0)
    for key in ("counts", "level", "peak", "mark"):
        state.pop(key, None)
    state["points"].clear()
    state["loss"].clear()
    state.pop("rates", None)
    state.pop("alerts", None)
    state["v"] = [0.0] * 18
    pause_button.configure(text="Pause")
    table.delete(*table.get_children())
    if not ok:
        status.configure(text="Idle")
        messagebox.showerror("Cannot start", "Check the CSV file and settings.")


def apply_settings():
    try:
        ok = (state["started"] and lib.db_rates(float(rin.get()), float(rout.get()))
              and lib.db_capacity(int(cap.get())))
    except (ValueError, OverflowError):
        ok = False
    if not ok:
        messagebox.showerror("Configuration", "Start the replay and check the values.")


def pause_resume():
    if state["started"]:
        state["paused"] = not state["paused"]
        pause_button.configure(text="Resume" if state["paused"] else "Pause")


def save_exports():
    if not state["started"]:
        messagebox.showwarning("Export", "No active replay to export.")
    elif lib.db_save():
        messagebox.showinfo("Export", "configuration.csv, statistics.csv and "
                                      "queue_snapshot.csv were exported.")
    else:
        messagebox.showerror("Export", "Export failed.")


def compare():
    try:
        with open(os.path.join(HERE, "..", "evaluation", "results.csv"),
                  newline="", encoding="utf-8") as stream:
            rows = [r for r in csv.DictReader(stream)
                    if r.get("scenario") == "rafales" and r.get("policy") == policy.get()]
    except OSError:
        rows = []
    if not rows:
        messagebox.showinfo("Evaluation", "No results. Run make eval.")
        return
    win = tk.Toplevel(root)
    win.title(f"Evaluation, burst, {policy.get()}")
    win.geometry("820x540")
    c = THEMES[state["theme"]]
    chart = tk.Canvas(win, bg=c["card"], highlightthickness=0)
    chart.pack(fill="both", expand=True)

    def draw(event):
        chart.delete("all")
        groups = [
            ("Packet loss (%)", [(float(r["rejected"]) + float(r["overwritten"])) * 100
                                       / max(float(r["received"]), 1) for r in rows]),
            ("Circular dequeue (ns)", [float(r["circ_deq_ns"]) for r in rows]),
            ("Shifting dequeue (ns)", [float(r["shift_deq_ns"]) for r in rows]),
        ]
        h, slot = event.height / 3, (event.width - 40) / len(rows)
        for g, (title, values) in enumerate(groups):
            base = (g + 1) * h - 22
            chart.create_text(20, g * h + 10, text=title, anchor="nw", fill=c["text"],
                              font=(FONT, 10, "bold"))
            top_value = max(values) or 1
            for i, value in enumerate(values):
                x = 20 + i * slot + slot * .25
                y = base - (h - 68) * value / top_value
                chart.create_rectangle(x, y, x + slot * .5, base, fill=c["accent"], outline="")
                chart.create_text(x + slot * .25, y - 9, text=f"{value:.1f}", fill=c["muted"])
                chart.create_text(x + slot * .25, base + 10, text=rows[i]["capacity"], fill=c["muted"])

    chart.bind("<Configure>", draw)


actions = ttk.Frame(config, style="Card.TFrame")
actions.pack(fill="x", pady=(10, 0))
ttk.Button(actions, text="▶  Start", style="Primary.TButton", command=start).pack(side="left")
pause_button = ttk.Button(actions, text="Pause", style="Warn.TButton", command=pause_resume)
pause_button.pack(side="left", padx=6)
ttk.Button(actions, text="Apply", style="Info.TButton", command=apply_settings).pack(side="left")
ttk.Button(actions, text="Export", style="Alt.TButton", command=save_exports).pack(side="left", padx=6)
ttk.Button(actions, text="Evaluation", style="Alt.TButton", command=compare).pack(side="right")

# Metric cards
metrics = ttk.Frame(main)
metrics.pack(fill="x", pady=(0, 12))
values = []
for i, text in enumerate(("Packets received", "Buffer usage", "Packets lost", "Average size", "Loss rate")):
    metrics.columnconfigure(i, weight=1, uniform="m")
    box = tk.Frame(metrics, bg=VIVID[i], padx=16, pady=10)
    box.grid(row=0, column=i, sticky="ew", padx=(0 if i == 0 else 8, 0))
    labels = []
    for txt, size in ((text, 10), ("0", 24), (" ", 9)):
        w = tk.Label(box, text=txt, bg=VIVID[i], fg="#FFFFFF", font=(FONT, size, "bold"))
        w.pack(anchor="w")
        labels.append(w)
    values.append(labels[1:])

# Alert banner, traffic line and the real buffer slots
alert = tk.Label(main, text="Ready", bg="#475569", fg="#FFFFFF", font=(FONT, 10, "bold"), pady=4)
alert.pack(fill="x")
traffic = label(main, "In 0 pkt/s   Out 0 pkt/s   Peak usage 0%", "Sub")
traffic.pack(anchor="w", pady=4)
slot_card = card(main)
slot_card.pack(fill="x", pady=(0, 10))
rates_canvas = tk.Canvas(slot_card, height=70, highlightthickness=0)
rates_canvas.pack(side="bottom", fill="x")
slot_title = label(slot_card, "Buffer slots", "Bold")
slot_title.pack(anchor="w")
slots = tk.Canvas(slot_card, height=78, highlightthickness=0)
slots.pack(fill="x", pady=4)
details = label(slot_card, "Click a filled slot or a table row to inspect a packet.")
details.pack(anchor="w")

tabs = ttk.Notebook(main)
tabs.pack(fill="both", expand=True)
charts = ttk.Frame(tabs, padding=(0, 10))
packets = ttk.Frame(tabs, style="Card.TFrame", padding=8)
tabs.add(charts, text="Live view")
tabs.add(packets, text="Queued packets (first 200)")
charts.rowconfigure(0, weight=1)

def chart_card(column, weight, title):
    charts.columnconfigure(column, weight=weight, uniform="c")
    box = card(charts, row=0, column=column, sticky="nsew", padx=(0 if column == 0 else 10, 0))
    label(box, title, "Bold").pack(anchor="w")
    canvas = tk.Canvas(box, width=50, height=280, highlightthickness=0)
    canvas.pack(fill="both", expand=True, pady=(8, 0))
    return canvas

ring = chart_card(0, 2, "Circular buffer (yellow = head, pink = tail)")
history = chart_card(1, 3, "Usage (cyan) and loss rate (pink), 0-100%")
donut = chart_card(2, 2, "Protocol mix")

journal = ttk.Frame(tabs, style="Card.TFrame", padding=8)
tabs.add(journal, text="Activity log")
events = []

def log(message):
    stamp = time.strftime("%Y-%m-%d %H:%M:%S")
    events.append((stamp, message))
    del events[:-1000]
    log_list.insert(0, f"{stamp}   {message}")
    log_list.delete(300, "end")

def export_log():
    target = filedialog.asksaveasfilename(defaultextension=".csv", initialfile="activity_log.csv")
    if target:
        with open(target, "w", newline="", encoding="utf-8") as stream:
            csv.writer(stream).writerows([("timestamp", "event")] + events)


ttk.Button(journal, text="Export log", command=export_log).pack(anchor="e")
log_list = tk.Listbox(journal, height=6, borderwidth=0, highlightthickness=0)
log_list.pack(fill="both", expand=True, pady=(8, 0))

search = tk.StringVar()
bar = ttk.Frame(packets, style="Card.TFrame")
bar.pack(fill="x", pady=(0, 8))
label(bar, "Filter (IP or protocol)").pack(side="left", padx=(0, 8))
ttk.Entry(bar, textvariable=search, width=30).pack(side="left")
only = ttk.Combobox(bar, values=["ALL"] + PROTOS, width=9, state="readonly")
only.current(0)
only.pack(side="left", padx=8)
sortbar = ttk.Frame(packets, style="Card.TFrame")
sortbar.pack(fill="x", pady=(0, 6))
label(sortbar, "Sort algorithm", "Muted").pack(side="left", padx=(0, 6))
algo = ttk.Combobox(sortbar, values=ALGOS, width=14, state="readonly")
algo.current(2); algo.pack(side="left")
order = ttk.Combobox(sortbar, values=["Ascending", "Descending"], width=12, state="readonly")
order.current(0); order.pack(side="left", padx=6)
def compare_sorts():
    if not state["started"]:
        return messagebox.showerror("Sorting", "Start the replay first.")
    key, lines = 1 if state["sort"] == "Taille" else 0, []
    for i, name in enumerate(ALGOS):
        out = (C.c_double * 4)()
        if lib.db_sort(i, key, order.current(), out):
            lines.append(f"{name}: {out[0]:.3f} ms, {out[1]:.0f} comparisons, {out[2]:.0f} moves")
    messagebox.showinfo("Sort comparison", "\n".join(lines))
ttk.Button(sortbar, text="Compare sorts", command=compare_sorts).pack(side="left")
table = ttk.Treeview(packets, columns=COLS, show="headings", height=6)
scroll = ttk.Scrollbar(packets, orient="vertical", command=table.yview)
table.configure(yscrollcommand=scroll.set)
scroll.pack(side="right", fill="y")
table.pack(fill="both", expand=True)

def sort_by(column):
    state["sort"] = column if state["sort"] != column else None
    refresh_table()

for col in COLS:
    table.heading(col, text=col, command=lambda col=col: sort_by(col))
    table.column(col, width=150, anchor="w")
    table.heading(col, text=dict(zip(COLS, ["Timestamp", "Source", "Destination", "Protocol", "Size"]))[col])

def refresh_table():
    if not state["started"]:
        return
    buffer, rows, index = C.create_string_buffer(256), [], 0
    get = lib.db_packet
    if state["sort"] in ("Horodatage", "Taille"):
        out = (C.c_double * 4)()
        if lib.db_sort(algo.current(), int(state["sort"] == "Taille"), order.current(), out):
            get = lib.db_sorted
    while get(index, buffer, 256):
        rows.append(buffer.value.decode(errors="replace").split(","))
        index += 1
    query = search.get().strip().lower()
    rows = [r for r in rows if len(r) == len(COLS) and query in ",".join(r).lower()
            and only.get() in ("ALL", r[3].strip().upper())]
    if state["sort"] not in (None, "Horodatage", "Taille"):
        k = COLS.index(state["sort"])
        try:
            rows.sort(key=lambda r: float(r[k]))
        except ValueError:
            rows.sort(key=lambda r: r[k].lower())
    table.delete(*table.get_children())
    for row in rows[:200]:
        table.insert("", "end", values=row, tags=(row[3].strip().upper(),))

def show_packet(row, where):
    names = ("Time", "Source", "Destination", "Protocol", "Size (B)")
    details.configure(text=where + "   " + "   |   ".join(f"{a}: {b}" for a, b in zip(names, row)))

def table_click(_event):
    chosen = table.selection()
    if chosen:
        show_packet(table.item(chosen[0], "values"), "Selected")


table.bind("<<TreeviewSelect>>", table_click)

def slot_click(event):
    n, capacity, head = (int(x) for x in state["v"][:3])
    if not state["started"] or not capacity:
        return
    index = int(event.x / max(slots.winfo_width(), 1) * min(capacity, 100))
    index += 100 * (event.y > 39 and capacity > 100)
    if capacity <= 100:
        index = min(index, capacity - 1)
    offset = (index - head) % capacity
    buffer = C.create_string_buffer(256)
    if offset < n and lib.db_packet(offset, buffer, 256):
        show_packet(buffer.value.decode(errors="replace").split(","), f"Slot {index}")
    else:
        details.configure(text=f"Slot {index} is empty.")


slots.bind("<Button-1>", slot_click)

def draw_slots():
    c = THEMES[state["theme"]]
    slots.delete("all")
    n, capacity, head, tail = (int(x) for x in state["v"][:4])
    slot_title.configure(text=f"Buffer slots   HEAD = {head} (yellow)   TAIL = {tail} (pink)")
    if not capacity:
        return
    per_row = min(capacity, 100)
    width = slots.winfo_width() / per_row
    for i in range(min(capacity, 200)):
        x, y = (i % per_row) * width, 39 * (i // per_row)
        fill = "#22D3EE" if (i - head) % capacity < n else c["alt"]
        fill = "#FDE047" if i == head else "#F472B6" if i == tail else fill
        slots.create_rectangle(x + 1, y + 2, x + width - 1, y + 24, fill=fill, outline="")
        if i % 10 == 0 or i == capacity - 1:
            slots.create_text(x + width / 2, y + 32, text=str(i), fill=c["muted"], font=(FONT, 8))
    if capacity > 200:
        slot_title.configure(text=slot_title.cget("text") + "   (first 200 slots shown)")

def update_events(v):
    now, n, capacity = time.time(), int(v[0]), int(v[1])
    received, rejected, overwritten = v[4], v[7], v[8]
    current = (received, rejected, overwritten, received - rejected - overwritten - n)
    old = state.get("counts", (0, 0, 0, 0))
    for new, before, text in zip(current, old, ("inserted or offered", "rejected", "overwritten", "removed")):
        if new > before:
            log(f"{new - before:.0f} packet(s) {text}  (head {int(v[2])}, tail {int(v[3])})")
    state["counts"] = current
    usage = n / capacity if capacity else 0
    level = ("CRITICAL: buffer full" if usage >= 1 else "CRITICAL: usage at 95% or more" if usage >= .95
             else "WARNING: usage at 80% or more" if usage >= .8 else "Buffer empty" if n == 0 else "Buffer OK")
    if level != state.get("level"):
        state["level"] = level
        log(level)
    lost = current[1] + current[2] > old[1] + old[2]
    color = "#DC2626" if usage >= .95 else "#D97706" if usage >= .8 or lost else "#059669"
    alert.configure(text=level + ("   Packets are being lost" if lost else ""), bg=color)
    state["peak"] = max(state.get("peak", 0), usage)
    then, got, out = state.setdefault("mark", (now, received, current[3]))
    if now - then >= 1:
        traffic.configure(text=f"In {(received - got) / (now - then):.0f} pkt/s   "
                               f"Out {(current[3] - out) / (now - then):.0f} pkt/s   "
                               f"Peak usage {state['peak']:.0%}")
        state.setdefault("rates", []).append(((received - got) / (now - then), (current[3] - out) / (now - then)))
        del state["rates"][:-60]
        state["mark"] = (now, received, current[3])

def draw_history():
    c = THEMES[state["theme"]]
    history.delete("all")
    w, h = history.winfo_width(), history.winfo_height()
    for f in (0, .25, .5, .75, 1):
        y = 3 + f * (h - 6)
        history.create_line(0, y, w, y, fill=c["line"])
    for key, color in (("points", "#22D3EE"), ("loss", "#F472B6")):
        points = state[key]
        if len(points) > 1:
            coords = []
            for i, p in enumerate(points):
                coords += [i * w / (len(points) - 1), h - 3 - min(p, 1) * (h - 6)]
            history.create_line(*coords, fill=color, width=3)

def draw_ring():
    c, v = THEMES[state["theme"]], state["v"]
    ring.delete("all")
    w, h = ring.winfo_width(), ring.winfo_height()
    r = max(min(w, h) / 2 - 16, 20)
    n, capacity, head, tail = (int(x) for x in v[:4])
    box = (w / 2 - r, h / 2 - r, w / 2 + r, h / 2 + r)
    ring.create_oval(*box, outline=c["alt"], width=22)
    if capacity:
        ratio = n / capacity
        color = "#34D399" if ratio < .6 else "#FBBF24" if ratio < .85 else "#FB7185"
        step = 360 / capacity
        if n:
            ring.create_arc(*box, start=90 - head * step, extent=-min(ratio * 360, 359.9),
                            style="arc", outline=color, width=22)
        for pos, col in ((head, "#FDE047"), (tail, "#F472B6")):
            ring.create_arc(*box, start=90 - pos * step + 3, extent=-6,
                            style="arc", outline=col, width=30)
        ring.create_text(w / 2, h / 2, text=f"{ratio:.0%}", fill=c["text"], font=(FONT, 22, "bold"))

def draw_donut():
    c = THEMES[state["theme"]]
    donut.delete("all")
    w, h = donut.winfo_width(), donut.winfo_height()
    counts = state["v"][13:17]
    total = sum(counts)
    r = max(min(w, h - 90) / 2 - 12, 20)
    cy = r + 14
    box = (w / 2 - r, cy - r, w / 2 + r, cy + r)
    donut.create_oval(*box, outline=c["alt"], width=20)
    angle = 90
    for i, count in enumerate(counts):
        if total and count:
            extent = min(360 * count / total, 359.9)
            donut.create_arc(*box, start=angle, extent=-extent, style="arc",
                             outline=PCOL[i], width=20)
            angle -= extent
        x, y = w * (.08 if i % 2 == 0 else .55), h - 58 + 26 * (i // 2)
        donut.create_oval(x, y, x + 10, y + 10, fill=PCOL[i], outline="")
        donut.create_text(x + 17, y + 5, anchor="w", fill=c["text"], font=(FONT, 10),
                          text=f"{PROTOS[i]}  {count:,.0f}")

def draw_rates():
    c = THEMES[state["theme"]]
    rates_canvas.delete("all")
    data, w = state.get("rates", []), rates_canvas.winfo_width()
    top = max([max(r) for r in data] + [1])
    rates_canvas.create_text(6, 9, anchor="w", fill=c["muted"], text=f"Arrivals (cyan) / removals (pink), max {top:.0f} pkt/s")
    for i, color in enumerate(("#22D3EE", "#F472B6")):
        if len(data) > 1:
            rates_canvas.create_line(*[p for x, r in enumerate(data)
                                       for p in (x * w / (len(data) - 1), 66 - 46 * r[i] / top)], fill=color, width=2)

def apply_theme():
    c = THEMES[state["theme"]]
    root.configure(bg=c["bg"])
    page.configure(bg=c["bg"], yscrollincrement=20)
    style.configure(".", background=c["bg"], foreground=c["text"], font=(FONT, 10),
                    bordercolor=c["line"], lightcolor=c["line"], darkcolor=c["line"],
                    troughcolor=c["alt"])
    style.configure("Card.TFrame", background=c["card"])
    for name, fg, font, bg in (
            ("Title", "text", (FONT, 18, "bold"), "bg"), ("Sub", "muted", (FONT, 10), "bg"),
            ("Card", "text", (FONT, 10), "card"), ("Bold", "text", (FONT, 10, "bold"), "card"),
            ("Muted", "muted", (FONT, 9), "card"), ("Metric", "text", (FONT, 18, "bold"), "card")):
        style.configure(f"{name}.TLabel", foreground=c[fg], font=font, background=c[bg])
    style.configure("TButton", background=c["alt"], padding=(14, 6))
    style.map("TButton", background=[("active", c["line"])])
    for name in ("TEntry", "TCombobox"):
        style.configure(name, fieldbackground=c["card"], foreground=c["text"],
                        insertcolor=c["text"], arrowcolor=c["text"], padding=5)
    style.map("TCombobox", fieldbackground=[("readonly", c["card"])],
              foreground=[("readonly", c["text"])])
    style.configure("TNotebook.Tab", background=c["bg"], padding=(16, 6))
    style.map("TNotebook.Tab", background=[("selected", c["card"])])
    style.configure("Treeview", background=c["card"], fieldbackground=c["card"], rowheight=26)
    style.map("Treeview", background=[("selected", c["accent"])],
              foreground=[("selected", "#FFFFFF")])
    style.configure("Treeview.Heading", background=c["alt"], font=(FONT, 9, "bold"))
    for name, color in (("Primary", "#059669"), ("Warn", "#D97706"), ("Info", "#0284C7"), ("Alt", "#7C3AED")):
        style.configure(f"{name}.TButton", background=color, foreground="#FFFFFF")
        style.map(f"{name}.TButton", background=[("active", color)])
    for proto, color in zip(PROTOS, PCOL):
        table.tag_configure(proto, foreground=color)
    log_list.configure(bg=c["card"], fg=c["text"])
    for canvas in (slots, ring, history, donut, rates_canvas):
        canvas.configure(bg=c["card"])

def toggle_theme():
    state["theme"] = "dark" if state["theme"] == "light" else "light"
    theme_button.configure(text="Light mode" if state["theme"] == "dark" else "Dark mode")
    apply_theme()

def tick():
    now = time.time()
    dt, state["last"] = now - state["last"], now
    if state["started"]:
        if not state["paused"] and not lib.db_update(dt):
            pause_resume()
            messagebox.showerror("Replay", "The engine reported an error.")
        raw = (C.c_double * 18)()
        lib.db_state(raw)
        v = state["v"] = list(raw)
        n, capacity = int(v[0]), max(int(v[1]), 1)
        if not state["paused"]:
            update_events(v)
            text = C.create_string_buffer(512)
            total = lib.db_alerts(text, 512)
            if total < state.get("alerts", 0):
                state["alerts"] = 0
            if total > state.get("alerts", 0):
                for line in text.value.decode().split("|")[:4]:
                    log("ANOMALY: " + line)
                state["alerts"] = total
        rate = (v[7] + v[8]) / v[4] if v[4] else 0
        shown = (
            (f"{v[4]:,.0f}", "read from the CSV"),
            (f"{n / capacity:.0%}", f"{n} of {int(v[1])} slots"),
            (f"{v[7] + v[8]:,.0f}", f"{v[7]:.0f} rejected, {v[8]:.0f} overwritten"),
            (f"{v[12]:,.0f} B", "per packet"),
            (f"{rate:.1%}", "Healthy" if rate < .01 else "Buffer under pressure"),
        )
        for (value, detail), (a, b) in zip(values, shown):
            value.configure(text=a)
            detail.configure(text=b)
        if not state["paused"]:
            state["points"].append(n / capacity)
            state["loss"].append(rate)
            del state["points"][:-200], state["loss"][:-200]
        status.configure(text="File finished" if v[17] else
                         "Paused" if state["paused"] else "Running")
        state["ticks"] += 1
        if state["ticks"] % 5 == 0:
            refresh_table()
    draw_history()
    draw_ring()
    draw_donut()
    draw_slots()
    draw_rates()
    root.after(100, tick)

theme_button.configure(command=toggle_theme)
policy.bind("<<ComboboxSelected>>", lambda _e: start() if state["started"] else None)
apply_theme()
tick()
root.mainloop()