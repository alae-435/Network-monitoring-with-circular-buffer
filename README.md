# Network monitoring with circular buffer

| Dossier / fichier | Rôle |
|---|---|
| `file_circulaire/` | File circulaire en C et tests |
| `replay.c`, `csv_reader.c`, `exports.c`, `generate_csv.c` | Données, replay, exports |
| `dashboard/` | Tableau de bord Python/Tkinter |
| `evaluation/` | Comparaison avec la file à décalage |

Prérequis : gcc, make, Python 3 avec Tkinter (sous Windows : Python 64 bits et MSYS2, commande `mingw32-make`).

    make run     # génère les CSV et ouvre le tableau de bord
    make eval    # évaluation (nécessaire pour le bouton Comparaison)
    make test    # tous les tests

## Détection d'anomalies et tri

- `anomaly_detection.c` : alertes par fenêtre d'une seconde (plus de 100 paquets/s, 100 000 octets/s ou 20 paquets par IP source). Les seuils sont définis dans `replay_init`.
- `dashboard/packet_sort.c` : Bubble, Insertion et Merge Sort sur une copie de la file.
