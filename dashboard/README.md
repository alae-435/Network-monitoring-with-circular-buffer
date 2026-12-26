# Network Traffic Monitoring

## Description

A network traffic monitoring dashboard developed
with Python and Streamlit.

The application simulates network packet arrivals,
processing and circular buffer management.

## Features

- Real-time network traffic simulation
- Circular buffer visualization
- Head and Tail visualization
- Configurable buffer capacity
- Configurable arrival and processing rates
- Reject and Overwrite policies
- CSV file import and export
- Packet sorting
- Protocol distribution
- Packet size distribution
- Real-time performance statistics
- Overflow policy comparison
- Start, Pause, Resume and Reset controls

## Technologies

- Python
- Streamlit
- Pandas
- Plotly

## Installation

```bash
python -m pip install -r requirements.txt
```

## Run the application

```bash
python -m streamlit run app.py
```

## Project Structure

- app.py: Main dashboard application
- data/: Network traffic datasets
- src/: Source code directory
- .streamlit/: Dashboard configuration
- requirements.txt: Python dependencies

## Current Status

The dashboard currently uses a Python simulation.
Integration with the C circular buffer engine
and the replay module is pending.

## Academic Project

Task 3: Dashboard and Network Traffic Visualization