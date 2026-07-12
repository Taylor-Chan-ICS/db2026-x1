#!/bin/bash
PERF=/usr/lib/linux-tools-6.8.0-134/perf
BIN=/mnt/c/Users/19026/db2026-x1/build/bin/rmdb
cd ~
rm -rf bench_db server.log perf.data
$BIN bench_db > server.log 2>&1 &
sleep 2
SRV=$(pgrep -f "bin/rmdb bench_db" | head -1)
python3 /mnt/c/Users/19026/db2026-x1/build/bench.py 20 &
BENCH=$!
sleep 3
$PERF record -F 500 -g -p $SRV -o ~/perf.data -- sleep 12 2>/dev/null
wait $BENCH
kill $SRV 2>/dev/null
$PERF report -i ~/perf.data --stdio --percent-limit 1.5 2>/dev/null | grep -vE '^\s*\|' | head -70
