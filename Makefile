CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra
CORE = replay.c csv_reader.c exports.c anomaly_detection.c file_circulaire/circular_queue.c
ifeq ($(OS),Windows_NT)
LIB = dashboard/replay.dll
PY = python
else
LIB = dashboard/libreplay.so
PY = python3
endif

all: app generate dashboard eval_bin
app: main.c $(CORE)
	$(CC) $(CFLAGS) $^ -o $@ -lm
generate: generate_csv.c
	$(CC) $(CFLAGS) $< -o $@
data: generate
	./generate
dashboard: $(LIB)
$(LIB): dashboard/bridge.c dashboard/packet_sort.c $(CORE)
	$(CC) $(CFLAGS) -shared -fPIC $^ -o $@ -lm
run: dashboard data
	$(PY) dashboard/dashboard.py
eval_bin: evaluation/eval.c csv_reader.c file_circulaire/circular_queue.c
	$(CC) $(CFLAGS) $^ -o $@ -lm
eval: eval_bin data
	./eval_bin packets_20000.csv
test: data eval_bin
	$(MAKE) -C file_circulaire test
	$(CC) $(CFLAGS) test_replay.c $(CORE) -o test_replay -lm && ./test_replay
	$(CC) $(CFLAGS) test_exports.c $(CORE) -o test_exports -lm && ./test_exports
	./eval_bin packets_5000.csv
	$(CC) $(CFLAGS) dashboard/test_packet_sort.c dashboard/packet_sort.c file_circulaire/circular_queue.c -o test_sort && ./test_sort
	$(CC) $(CFLAGS) test_extra.c $(CORE) -o test_extra -lm && ./test_extra
.PHONY: all data dashboard run eval test
