import time
import streamlit as st
import plotly.graph_objects as go
import plotly.express as px
import pandas as pd
import math

# Configuration de la page
st.set_page_config(
    page_title="Network Traffic Monitoring",
    page_icon="🌐",
    layout="wide"
)

# Initialisation des compteurs
if "status" not in st.session_state:
    st.session_state.status = "Stopped"

if "received" not in st.session_state:
    st.session_state.received = 0

if "head" not in st.session_state:
    st.session_state.head = 0

if "packets" not in st.session_state:
    st.session_state.packets = 0

if "overwritten" not in st.session_state:
    st.session_state.overwritten = 0

if "rejected" not in st.session_state:
    st.session_state.rejected = 0

if "processed" not in st.session_state:
    st.session_state.processed = 0

if "history" not in st.session_state:
    st.session_state.history = []

if "elapsed" not in st.session_state:
    st.session_state.elapsed = 0

# Titre principal
st.title("🌐 Network Traffic Monitoring")
st.caption("Circular Buffer Monitoring Dashboard")

st.info("Demo mode - Simulated data")

# Barre latérale
st.sidebar.title("⚙️ Configuration")

capacity = st.sidebar.slider(
    "Buffer Capacity",
    min_value=10,
    max_value=1000,
    value=100
)

speed = st.sidebar.slider(
    "Arrival Rate (packets/s)",
    min_value=1,
    max_value=100,
    value=10
)

processing_speed = st.sidebar.slider(
    "Processing Rate (packets/s)",
    min_value=0,
    max_value=100,
    value=5
)
policy = st.sidebar.selectbox(
    "Overflow Policy",
    ["Overwrite", "Reject"]
)

# Boutons de contrôle
st.header("🎮 Replay Controls")

col1, col2, col3, col4 = st.columns(4)

with col1:
    if st.button("▶ Start"):
        st.session_state.status = "Running"

with col2:
    if st.button("⏸ Pause"):
        st.session_state.status = "Paused"

with col3:
    if st.button("▶ Resume"):
        st.session_state.status = "Running"

with col4:
    if st.button("🔄 Reset"):
        st.session_state.status = "Stopped"
        st.session_state.received = 0
        st.session_state.packets = 0
        st.session_state.head = 0
        st.session_state.overwritten = 0
        st.session_state.rejected = 0  
        st.session_state.processed = 0      
        st.session_state.history = []
        st.session_state.csv_index = 0
        st.session_state.elapsed = 0
# État du système
if st.session_state.status == "Running":
    st.success("System Running")

elif st.session_state.status == "Paused":
    st.warning("System Paused")

else:
    st.info("System Stopped")

st.divider()

# Réinitialisation si la capacité change
if st.session_state.get("old_capacity") != capacity:
    st.session_state.old_capacity = capacity
    st.session_state.packets = 0
    st.session_state.head = 0
    st.session_state.received = 0
    st.session_state.overwritten = 0
    st.session_state.rejected = 0
    st.session_state.processed = 0

 # Sélection du fichier CSV
csv_file = st.sidebar.file_uploader(
    "Select CSV File",
    type=["csv"]
)
csv_data = None

if csv_file is not None:
    try:
        csv_file.seek(0)
        csv_data = pd.read_csv(csv_file)
        csv_data.columns = csv_data.columns.str.strip().str.title()

        if csv_data.empty:
            st.sidebar.error("The CSV file is empty.")
            st.stop()

    except Exception:
        st.sidebar.error("Invalid CSV file.")
        st.stop()

file_id = csv_file.file_id if csv_file is not None else None

if st.session_state.get("last_file_id") != file_id:
    st.session_state.last_file_id = file_id
    st.session_state.csv_index = 0
    st.session_state.received = 0
    st.session_state.processed = 0
    st.session_state.packets = 0
    st.session_state.head = 0
    st.session_state.overwritten = 0
    st.session_state.rejected = 0
    st.session_state.history = []
    st.session_state.elapsed = 0

if "csv_index" not in st.session_state:
    st.session_state.csv_index = 0
@st.fragment(run_every=1)
def live_simulation():
    # Simulation de l'arrivée des paquets
    if st.session_state.status == "Running":

        arrivals = speed

        if csv_data is not None:
            remaining = len(csv_data) - st.session_state.csv_index
            arrivals = min(speed, remaining)
            st.session_state.csv_index += arrivals

        for _ in range(arrivals):

            st.session_state.received += 1

            if st.session_state.packets < capacity:
                st.session_state.packets += 1

            elif policy == "Overwrite":
                st.session_state.head = (
                    st.session_state.head + 1
                ) % capacity

                st.session_state.overwritten += 1

            else:
                st.session_state.rejected += 1


    # Traitement des paquets
    if st.session_state.status == "Running":
        processed_now = min(
            processing_speed,
            st.session_state.packets
        )

        st.session_state.packets -= processed_now

        st.session_state.head = (
            st.session_state.head + processed_now
        ) % capacity

        st.session_state.processed += processed_now
    packets = st.session_state.packets
    occupation = packets / capacity * 100
    head = st.session_state.head
    tail = (head + packets) % capacity

    # Historique des statistiques
    if st.session_state.status == "Running":
        st.session_state.elapsed += 1

        st.session_state.history.append({
            "Time": st.session_state.elapsed,
            "Occupation": occupation,
            "Received": st.session_state.received,
            "Processed": st.session_state.processed,
            "Overwritten": st.session_state.overwritten,
            "Rejected": st.session_state.rejected
        })
        st.session_state.history = st.session_state.history[-600:]

    # Statistiques
    st.header("📊 Buffer Statistics")

    c1, c2, c3, c4 = st.columns(4)

    c1.metric("Occupation", f"{occupation:.1f}%")
    c2.metric("Packets", packets)
    c3.metric("Head", head)
    c4.metric("Tail", tail)

    st.progress(occupation / 100)

    st.divider()

    # Informations supplémentaires
    st.header("📡 Network Information")

    a, b, c = st.columns(3)

    a.metric("Arrival Rate", f"{speed} pkt/s")
    b.metric("Buffer Capacity", capacity)
    c.metric(
        "Overwritten Packets",
        st.session_state.overwritten
    )

    d, e = st.columns(2)

    d.metric("Received Packets", st.session_state.received)
    e.metric("Rejected Packets", st.session_state.rejected)
    st.metric(
        "Processed Packets",
        st.session_state.processed
    )

    st.write("Overflow Policy:", policy)
    # Visualisation de la file circulaire
    st.divider()

    st.header("🔄 Circular Buffer Visualization")

    fig = go.Figure()

    x_values = []
    y_values = []
    colors = []
    labels = []

    for i in range(capacity):
        angle = 2 * math.pi * i / capacity

        x_values.append(math.cos(angle))
        y_values.append(math.sin(angle))

        is_occupied = (i - head) % capacity < packets

        colors.append("#2563EB" if is_occupied else "#D1D5DB")
        labels.append(f"Slot {i}")

    fig.add_trace(go.Scatter(
        x=x_values,
        y=y_values,
        mode="markers",
        marker=dict(
            size=12,
            color=colors
        ),
        text=labels,
        hoverinfo="text",
        showlegend=False
    ))
    # Affichage de Head et Tail
    for position, label, color in [
        (head, "HEAD", "green"),
        (tail, "TAIL", "red")
    ]:

        angle = 2 * math.pi * position / capacity

        fig.add_trace(go.Scatter(
            x=[1.2 * math.cos(angle)],
            y=[1.2 * math.sin(angle)],
            mode="markers+text",
            text=[label],
            textposition="top center",
            marker=dict(size=15, color=color),
            showlegend=False
        ))

    # Configuration du graphique
    fig.update_layout(
        height=500,
        xaxis=dict(visible=False),
        yaxis=dict(
            visible=False,
            scaleanchor="x",
            scaleratio=1
        ),
        margin=dict(l=30, r=30, t=40, b=30)
    )

    st.plotly_chart(fig, width="stretch")

    st.markdown(
        "🟦 Occupied | ⬜ Free | 🟢 Head | 🔴 Tail"
    )

    # Tableau des paquets réseau
    st.divider()

    st.header("📦 Network Packets")

   

    # Données de démonstration
    if csv_file is None:

        df = pd.DataFrame({
            "Timestamp": [
                "10:00:01",
                "10:00:02",
                "10:00:03",
                "10:00:04",
                "10:00:05"
            ],

            "Source": [
                "192.168.1.1",
                "192.168.1.2",
                "192.168.1.3",
                "192.168.1.4",
                "192.168.1.5"
            ],

            "Destination": [
                "192.168.1.10",
                "192.168.1.11",
                "192.168.1.12",
                "192.168.1.13",
                "192.168.1.14"
            ],

            "Protocol": [
                "TCP", "UDP", "HTTP", "TCP", "UDP"
            ],

            "Size": [
                1200, 800, 1500, 900, 600
            ]
        })

    else:
        df = csv_data.copy()

    # Trier les paquets
    sort_column = st.selectbox(
        "Sort packets by",
        df.columns.tolist()
    )

    ascending = st.checkbox(
        "Ascending order",
        value=True
    )

    df_sorted = df.sort_values(
        by=sort_column,
        ascending=ascending
    )

    # Afficher le tableau
    st.dataframe(
        df_sorted,
        width="stretch",
        hide_index=True
    )

    st.metric("Total Packets in Dataset", len(df))


    # Graphiques
    st.divider()

    st.header("📈 Network Traffic Analysis")

    col1, col2 = st.columns(2)

    # Graphique des protocoles
    with col1:

        if "Protocol" in df.columns:

            fig_protocol = px.pie(
                df,
                names="Protocol",
                title="Protocol Distribution",
                hole=0.4
            )

            st.plotly_chart(
                fig_protocol,
                width="stretch"
            )

    # Graphique de la taille des paquets
    with col2:

        if "Size" in df.columns:

            fig_size = px.histogram(
                df,
                x="Size",
                title="Packet Size Distribution",
                labels={"Size": "Packet Size (bytes)"}
            )

            st.plotly_chart(
                fig_size,
                width="stretch"
            )

    # Télécharger les données
    st.divider()

    st.download_button(
        label="📥 Download CSV",
        data=df.to_csv(index=False),
        file_name="network_packets.csv",
        mime="text/csv"
    )

    # Graphiques de comparaison
    st.divider()

    st.header("📊 Performance Analysis")

    st.caption("Real-time simulation performance data")

    # Données dynamiques de la simulation
    performance = pd.DataFrame(
        st.session_state.history,
        columns=[
            "Time",
            "Occupation",
            "Received",
            "Processed",
            "Overwritten",
            "Rejected"
        ]
    )

    # Evolution de l'occupation
    fig_occupation = px.line(
        performance,
        x="Time",
        y="Occupation",
        markers=True,
        title="Buffer Occupation Over Time",
        labels={
            "Time": "Time (seconds)",
            "Occupation": "Occupation (%)"
        }
    )

    st.plotly_chart(fig_occupation, width="stretch")

    # Comparaison des paquets
    col1, col2 = st.columns(2)

    with col1:

        fig_traffic = px.line(
            performance,
            x="Time",
            y=["Received", "Processed"],
            markers=True,
            title="Received vs Processed Packets"
        )

        st.plotly_chart(fig_traffic, width="stretch")

    # Comparaison des politiques
    with col2:

         if "comparison_results" not in st.session_state:
            st.session_state.comparison_results = {
                "Overwrite": 0,
                "Reject": 0
            }

         if st.button("Save Policy Results"):
            if policy == "Overwrite":
                st.session_state.comparison_results["Overwrite"] = (
                    st.session_state.overwritten
                )
            else:
                st.session_state.comparison_results["Reject"] = (
                    st.session_state.rejected
                )

         comparison = pd.DataFrame({
            "Policy": ["Overwrite", "Reject"],
            "Overwritten": [
                st.session_state.comparison_results["Overwrite"], 0
            ],
            "Rejected": [
                0, st.session_state.comparison_results["Reject"]
            ]
        })

         fig_comparison = px.bar(
            comparison,
            x="Policy",
            y=["Overwritten", "Rejected"],
            barmode="group",
            title="Overflow Policy Comparison"
        )

         st.plotly_chart(fig_comparison, width="stretch")

live_simulation()