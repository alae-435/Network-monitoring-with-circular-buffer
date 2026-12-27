import csv, ctypes as C, os, sys, time, tkinter as tk
from tkinter import ttk, filedialog, messagebox

HERE = os.path.dirname(os.path.abspath(__file__))
lib = C.CDLL(os.path.join(HERE, "replay.dll" if sys.platform == "win32" else "libreplay.so"))
lib.db_start.argtypes = [C.c_char_p, C.c_int, C.c_int, C.c_double, C.c_double]
lib.db_update.argtypes = [C.c_double]
lib.db_rates.argtypes = [C.c_double, C.c_double]
PROTOS = ["TCP", "UDP", "ICMP", "OTHER"]
COLS = ["Horodatage", "Source", "Destination", "Protocole", "Taille"]

root = tk.Tk()
root.title("Network Monitoring")
started, paused, last, ticks = False, False, time.time(), 0
sort_col = None

bar = ttk.Frame(root, padding=6); bar.pack(fill="x")
def field(label, value):
    ttk.Label(bar, text=label).pack(side="left", padx=(8, 2))
    v = tk.StringVar(value=value)
    ttk.Entry(bar, textvariable=v, width=8).pack(side="left")
    return v
path = tk.StringVar(value="packets_5000.csv")
ttk.Button(bar, text="CSV…", command=lambda: path.set(filedialog.askopenfilename() or path.get())).pack(side="left")
ttk.Label(bar, textvariable=path).pack(side="left")
cap, rin, rout = field("Capacité", "100"), field("Arrivées/s", "50"), field("Retraits/s", "40")
policy = ttk.Combobox(bar, values=["REJECT", "OVERWRITE"], width=11, state="readonly")
policy.current(1); policy.pack(side="left", padx=8)

def start():
    global started, paused
    try:
        started = bool(lib.db_start(path.get().encode(), int(cap.get()), policy.current(),
                                    float(rin.get()), float(rout.get())))
    except ValueError:
        started = False
    paused = False
    if not started: messagebox.showerror("Erreur", "Paramètres ou fichier CSV invalides")
def apply():
    try:
        ok = started and lib.db_rates(float(rin.get()), float(rout.get())) and lib.db_capacity(int(cap.get()))
    except ValueError:
        ok = False
    if not ok: messagebox.showerror("Erreur", "Démarrez le replay avec des valeurs valides")
def pause():
    global paused
    paused = not paused
def save():
    if started:
        messagebox.showinfo("Export", "Fichiers enregistrés" if lib.db_save() else "Échec de l'export")

def compare():
    try:
        rows = list(csv.DictReader(open(os.path.join(HERE, "..", "evaluation", "results.csv"))))
    except OSError:
        return messagebox.showerror("Erreur", "Lancez d'abord : make eval")
    rows = [r for r in rows if r["scenario"] == "rafales" and r["policy"] == policy.get()]
    w = tk.Toplevel(root); w.title("Comparaison (scénario rafales)")
    loss = [(float(r["rejected"]) + float(r["overwritten"])) * 100 / float(r["received"]) for r in rows]
    for title, series in [("Pertes (%) selon la capacité", [("pertes", "tomato", loss)]),
                          ("Temps de dequeue (ns) : circulaire (bleu) / décalage (orange)",
                           [("circ", "steelblue", [float(r["circ_deq_ns"]) for r in rows]),
                            ("shift", "orange", [float(r["shift_deq_ns"]) for r in rows])])]:
        ttk.Label(w, text=title).pack()
        cv = tk.Canvas(w, width=520, height=200, bg="white"); cv.pack(padx=8, pady=4)
        top = max(max(s[2]) for s in series) or 1
        for j, (_, color, vals) in enumerate(series):
            for i, v in enumerate(vals):
                x, y = 20 + i * 82 + j * 30, 175 - 150 * v / top
                cv.create_rectangle(x, y, x + 28, 175, fill=color)
                cv.create_text(x + 14, y - 8, text=f"{v:.0f}")
        for i, r in enumerate(rows):
            cv.create_text(45 + i * 82, 188, text=r["capacity"])

for text, cmd in [("Démarrer", start), ("Pause / Reprise", pause), ("Appliquer", apply),
                  ("Sauvegarder", save), ("Comparaison", compare)]:
    ttk.Button(bar, text=text, command=cmd).pack(side="left", padx=2)

info = ttk.Label(root, padding=6, justify="left"); info.pack(anchor="w")
gauge = tk.Canvas(root, height=50, bg="white"); gauge.pack(fill="x", padx=6)
history = tk.Canvas(root, height=100, bg="white"); history.pack(fill="x", padx=6, pady=4)
table = ttk.Treeview(root, columns=COLS, show="headings", height=12)
def sort_by(c):
    global sort_col
    sort_col = c
    refresh_table()
for c in COLS:
    cmd = (lambda c=c: sort_by(c)) if c in ("Horodatage", "Taille") else ""
    table.heading(c, text=c, command=cmd)
table.pack(fill="both", expand=True, padx=6, pady=6)
points = []

def refresh_table():
    buf, rows, i = C.create_string_buffer(128), [], 0
    while started and lib.db_packet(i, buf, 128):
        rows.append(buf.value.decode().split(",")); i += 1
    if sort_col: rows.sort(key=lambda r: float(r[COLS.index(sort_col)]))
    table.delete(*table.get_children())
    for r in rows[:200]: table.insert("", "end", values=r)

def tick():
    global last, ticks, paused
    now = time.time(); dt, last = now - last, now
    if started:
        if not paused and not lib.db_update(dt):
            paused = True
            messagebox.showerror("Erreur", "Le replay a échoué")
        v = (C.c_double * 18)(); lib.db_state(v)
        n, size, head, tail = (int(x) for x in v[:4])
        info.config(text=
            f"Occupation {n}/{size} ({100*n/size:.1f} %)   head={head}   tail={tail}   politique={['REJECT','OVERWRITE'][policy.current()]}\n"
            f"Reçus {v[4]:.0f}   Acceptés {v[5]:.0f}   Retirés {v[6]:.0f}   Rejetés {v[7]:.0f}   Écrasés {v[8]:.0f}   "
            f"Redimensionnement {v[9]:.0f}   Erreurs {v[10]:.0f}\n"
            f"Octets {v[11]:.0f}   Taille moyenne {v[12]:.1f}   " + "   ".join(f"{p} {v[13+i]:.0f}" for i, p in enumerate(PROTOS))
            + ("   — fin du fichier" if v[17] else ""))
        w = gauge.winfo_width()
        gauge.delete("all")
        gauge.create_rectangle(0, 15, w * n / size, 35, fill="steelblue")
        for name, pos, y in [("head", head, 7), ("tail", tail, 43)]:
            gauge.create_text(20 + (w - 40) * pos / size, y, text=name)
        if not paused:
            points.append(n / size); del points[:-200]
        history.delete("all")
        if len(points) > 1:
            history.create_line(*[c for i, p in enumerate(points) for c in (i * w / 199, 95 - 90 * p)], fill="steelblue")
        ticks += 1
        if ticks % 10 == 0 and not paused: refresh_table()
    root.after(100, tick)

# la politique est fixee au demarrage
policy.bind("<<ComboboxSelected>>", lambda _: start() if started else None)
tick()
root.mainloop()
