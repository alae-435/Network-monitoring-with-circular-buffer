import csv, ctypes as C, os, sys, time, tkinter as tk
from tkinter import ttk, filedialog, messagebox

HERE = os.path.dirname(os.path.abspath(__file__))
lib = C.CDLL(os.path.join(HERE, "replay.dll" if sys.platform == "win32" else "libreplay.so"))
lib.db_start.argtypes = [C.c_char_p, C.c_int, C.c_int, C.c_double, C.c_double]
lib.db_update.argtypes = [C.c_double]
lib.db_rates.argtypes = [C.c_double, C.c_double]

BG, CARD, LINE, TXT, MUTED = "#0f172a", "#1e293b", "#334155", "#f1f5f9", "#94a3b8"
BLUE, GREEN, ORANGE, RED, VIOLET = "#38bdf8", "#34d399", "#fbbf24", "#f87171", "#a78bfa"
FONT = "Segoe UI"
PROTOS = [("TCP", BLUE), ("UDP", GREEN), ("ICMP", ORANGE), ("OTHER", VIOLET)]
COLS = ["Horodatage", "Source", "Destination", "Protocole", "Taille"]

root = tk.Tk()
root.title("NetMonitor — Surveillance réseau")
root.geometry("1280x760"); root.minsize(1100, 680); root.configure(bg=BG)
style = ttk.Style(); style.theme_use("clam")
style.configure("Treeview", background=CARD, fieldbackground=CARD, foreground=TXT, rowheight=26, borderwidth=0, font=(FONT, 10))
style.configure("Treeview.Heading", background=LINE, foreground=TXT, relief="flat", font=(FONT, 10, "bold"))
style.map("Treeview.Heading", background=[("active", "#475569")])
style.configure("TCombobox", fieldbackground=BG, background=LINE, foreground=TXT, arrowcolor=TXT)
style.map("TCombobox", fieldbackground=[("readonly", BG)], foreground=[("readonly", TXT)])

def label(parent, text="", size=10, color=TXT, bold=False):
    return tk.Label(parent, text=text, bg=parent["bg"], fg=color, font=(FONT, size, "bold" if bold else "normal"))
def button(parent, text, cmd, color=LINE, fg=TXT):
    b = tk.Button(parent, text=text, command=cmd, bg=color, fg=fg, activebackground="#475569",
                  activeforeground=TXT, relief="flat", cursor="hand2", font=(FONT, 10, "bold"), pady=5)
    b.pack(fill="x", padx=16, pady=3)
    return b

# ---------- panneau de contrôle ----------
side = tk.Frame(root, bg=CARD, width=250); side.pack(side="left", fill="y"); side.pack_propagate(False)
label(side, "NetMonitor", 18, BLUE, True).pack(anchor="w", padx=16, pady=(16, 0))
label(side, "File circulaire • moteur C", 9, MUTED).pack(anchor="w", padx=16, pady=(0, 12))
path = tk.StringVar(value="packets_5000.csv")
filename = tk.StringVar(value=path.get())
label(side, "Jeu de données", color=MUTED).pack(anchor="w", padx=16)
def choose():
    p = filedialog.askopenfilename(filetypes=[("Fichiers CSV", "*.csv")])
    if p: path.set(p); filename.set(os.path.basename(p))
button(side, "Choisir un CSV…", choose)
tk.Label(side, textvariable=filename, bg=CARD, fg=TXT, font=(FONT, 9)).pack(anchor="w", padx=16)
def field(text, value):
    label(side, text, color=MUTED).pack(anchor="w", padx=16, pady=(8, 2))
    v = tk.StringVar(value=value)
    tk.Entry(side, textvariable=v, bg=BG, fg=TXT, insertbackground=TXT, relief="flat", font=(FONT, 11)).pack(fill="x", padx=16, ipady=3)
    return v
cap = field("Capacité (paquets)", "100")
rin = field("Arrivées / seconde", "50")
rout = field("Retraits / seconde", "40")
label(side, "Politique de débordement", color=MUTED).pack(anchor="w", padx=16, pady=(8, 2))
policy = ttk.Combobox(side, values=["REJECT", "OVERWRITE"], state="readonly")
policy.current(1); policy.pack(fill="x", padx=16, pady=(0, 10))

started, paused, last, ticks, sort_col = False, False, time.time(), 0, None
points = []

def start():
    global started, paused
    try:
        started = bool(lib.db_start(path.get().encode(), int(cap.get()), policy.current(), float(rin.get()), float(rout.get())))
    except ValueError:
        started = False
    paused = False; points.clear()
    pause_btn.config(text="⏸  Pause")
    if not started: messagebox.showerror("Erreur", "Paramètres ou fichier CSV invalides")
def pause():
    global paused
    if started:
        paused = not paused
        pause_btn.config(text="▶  Reprendre" if paused else "⏸  Pause")
def apply():
    try:
        ok = started and lib.db_rates(float(rin.get()), float(rout.get())) and lib.db_capacity(int(cap.get()))
    except ValueError:
        ok = False
    if not ok: messagebox.showerror("Erreur", "Démarrez le replay avec des valeurs valides")
    else: refresh_table()
def save():
    if started:
        messagebox.showinfo("Export", "Fichiers enregistrés dans " + os.getcwd() if lib.db_save() else "Échec de l'export")
def compare():
    try:
        with open(os.path.join(HERE, "..", "evaluation", "results.csv")) as f:
            rows = [r for r in csv.DictReader(f) if r["scenario"] == "rafales" and r["policy"] == policy.get()]
    except OSError:
        return messagebox.showerror("Erreur", "Lancez d'abord l'évaluation (eval_bin)")
    w = tk.Toplevel(root, bg=BG); w.title("Comparaison — scénario rafales")
    loss = [(float(r["rejected"]) + float(r["overwritten"])) * 100 / float(r["received"]) for r in rows]
    for title, series in [("Pertes (%) selon la capacité", [(RED, loss)]),
                          ("Temps de retrait (ns) : circulaire (bleu) / décalage (orange)",
                           [(BLUE, [float(r["circ_deq_ns"]) for r in rows]), (ORANGE, [float(r["shift_deq_ns"]) for r in rows])])]:
        label(w, title, 11, bold=True).pack(pady=(10, 2))
        cv = tk.Canvas(w, width=540, height=200, bg=CARD, highlightthickness=0); cv.pack(padx=12, pady=4)
        top = max(max(v) for _, v in series) or 1
        for j, (color, vals) in enumerate(series):
            for i, v in enumerate(vals):
                x, y = 22 + i * 86 + j * 30, 172 - 145 * v / top
                cv.create_rectangle(x, y, x + 28, 172, fill=color, width=0)
                cv.create_text(x + 14, y - 9, text=f"{v:.0f}", fill=TXT)
        for i, r in enumerate(rows):
            cv.create_text(48 + i * 86, 186, text=r["capacity"], fill=MUTED)

button(side, "▶  Démarrer", start, BLUE, BG)
pause_btn = button(side, "⏸  Pause", pause)
button(side, "Appliquer les réglages", apply)
button(side, "Sauvegarder", save)
button(side, "Comparaison", compare)

# ---------- zone principale ----------
main = tk.Frame(root, bg=BG); main.pack(side="left", fill="both", expand=True, padx=10, pady=8)
head_row = tk.Frame(main, bg=BG); head_row.pack(fill="x")
label(head_row, "Tableau de bord", 16, bold=True).pack(side="left")
status = label(head_row, "● Arrêté", 11, MUTED, True); status.pack(side="right")

cards = tk.Frame(main, bg=BG); cards.pack(fill="x", pady=6)
kpi = []
for i, (name, color) in enumerate([("OCCUPATION", BLUE), ("REÇUS", TXT), ("RETIRÉS", GREEN), ("REJETÉS", RED), ("ÉCRASÉS", ORANGE)]):
    f = tk.Frame(cards, bg=CARD); f.grid(row=0, column=i, sticky="nsew", padx=4)
    cards.columnconfigure(i, weight=1, uniform="k")
    label(f, name, 9, MUTED, True).pack(anchor="w", padx=12, pady=(8, 0))
    v = label(f, "—", 20, color, True); v.pack(anchor="w", padx=12, pady=(0, 6))
    kpi.append(v)

mid = tk.Frame(main, bg=BG); mid.pack(fill="x")
def panel(col, title, weight):
    f = tk.Frame(mid, bg=CARD); f.grid(row=0, column=col, sticky="nsew", padx=4)
    mid.columnconfigure(col, weight=weight, uniform="p")
    label(f, title, 10, bold=True).pack(anchor="w", padx=10, pady=(6, 0))
    cv = tk.Canvas(f, height=200, width=100, bg=CARD, highlightthickness=0); cv.pack(fill="both", expand=True, padx=6, pady=6)
    return cv
ring = panel(0, "File circulaire", 3)
history = panel(1, "Occupation dans le temps (%)", 4)
protos = panel(2, "Protocoles", 3)

detail = label(main, "Choisissez un CSV puis cliquez sur Démarrer.", 9, MUTED); detail.pack(anchor="w", padx=4, pady=4)
table = ttk.Treeview(main, columns=COLS, show="headings", height=6)
def sort_by(c):
    global sort_col
    sort_col = c; refresh_table()
for c in COLS:
    table.heading(c, text=c + ("  ↕" if c in ("Horodatage", "Taille") else ""))
    if c in ("Horodatage", "Taille"): table.heading(c, command=lambda c=c: sort_by(c))
    table.column(c, anchor="center", width=100)
table.tag_configure("odd", background="#243247")
table.pack(fill="both", expand=True, padx=4)

def refresh_table():
    buf, rows, i = C.create_string_buffer(128), [], 0
    while started and lib.db_packet(i, buf, 128):
        rows.append(buf.value.decode().split(",")); i += 1
    if sort_col: rows.sort(key=lambda r: float(r[COLS.index(sort_col)]))
    table.delete(*table.get_children())
    for i, r in enumerate(rows[:200]):
        table.insert("", "end", values=r, tags=("odd",) if i % 2 else ())

def draw(n, size, head, tail, counts):
    ring.delete("all")
    w, h = ring.winfo_width(), ring.winfo_height()
    x, y, r = w / 2, h / 2, min(w, h) / 2 - 24
    box = (x - r, y - r, x + r, y + r)
    ring.create_oval(*box, outline=LINE, width=18)
    if n:
        ring.create_arc(*box, start=90 - 360 * head / size, extent=-min(360 * n / size, 359.9), style="arc", outline=BLUE, width=18)
    for pos, color, off in [(head, GREEN, 8), (tail, RED, -8)]:
        a = 90 - 360 * pos / size
        ring.create_arc(x - r - off, y - r - off, x + r + off, y + r + off, start=a - 2, extent=4, style="arc", outline=color, width=14)
    ring.create_text(x, y - 14, text=f"{100 * n / size:.0f} %", fill=TXT, font=(FONT, 18, "bold"))
    ring.create_text(x, y + 10, text=f"head {head}", fill=GREEN, font=(FONT, 9))
    ring.create_text(x, y + 26, text=f"tail {tail}", fill=RED, font=(FONT, 9))

    history.delete("all")
    w, h = history.winfo_width(), history.winfo_height()
    for p in (0, 50, 100):
        gy = h - 14 - (h - 28) * p / 100
        history.create_line(30, gy, w, gy, fill=LINE)
        history.create_text(14, gy, text=p, fill=MUTED, font=(FONT, 8))
    if len(points) > 1:
        history.create_line(*[c for i, p in enumerate(points) for c in (30 + i * (w - 34) / 199, h - 14 - (h - 28) * p)], fill=BLUE, width=2)

    protos.delete("all")
    w, top = protos.winfo_width(), max(counts) or 1
    for i, ((name, color), v) in enumerate(zip(PROTOS, counts)):
        py = 22 + i * 46
        protos.create_text(6, py, text=name, anchor="w", fill=TXT, font=(FONT, 9, "bold"))
        protos.create_text(w - 6, py, text=f"{v:.0f}", anchor="e", fill=MUTED, font=(FONT, 9))
        protos.create_rectangle(6, py + 12, w - 6, py + 22, fill=LINE, width=0)
        protos.create_rectangle(6, py + 12, 6 + (w - 12) * v / top, py + 22, fill=color, width=0)

def tick():
    global last, ticks, paused
    now = time.time(); dt, last = now - last, now
    if started:
        if not paused and not lib.db_update(dt):
            paused = True
            messagebox.showerror("Erreur", "Le replay a échoué")
        v = (C.c_double * 18)(); lib.db_state(v)
        n, size, head, tail = (int(a) for a in v[:4])
        for w, text in zip(kpi, [f"{n}/{size}", f"{v[4]:.0f}", f"{v[6]:.0f}", f"{v[7]:.0f}", f"{v[8]:.0f}"]):
            w.config(text=text)
        detail.config(text=f"Acceptés {v[5]:.0f}   •   Redimensionnement {v[9]:.0f}   •   Lignes invalides {v[10]:.0f}   •   "
                           f"Octets retenus {v[11]:.0f}   •   Taille moyenne {v[12]:.1f} o   •   Politique {policy.get()}")
        state = ("● En pause", ORANGE) if paused else ("● Fin du fichier", BLUE) if v[17] else ("● En cours", GREEN)
        status.config(text=state[0], fg=state[1])
        if not paused and not v[17]:
            points.append(n / size); del points[:-200]
        draw(n, size, head, tail, list(v[13:17]))
        ticks += 1
        if ticks % 10 == 0 and not paused: refresh_table()
    root.after(100, tick)

policy.bind("<<ComboboxSelected>>", lambda _: start() if started else None)
tick()
root.mainloop()
