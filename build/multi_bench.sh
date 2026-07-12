#!/bin/bash
BIN=/mnt/c/Users/19026/db2026-x1/build/bin/rmdb
cd ~
rm -rf bench_db server.log
$BIN bench_db > server.log 2>&1 &
sleep 2
SRV=$(pgrep -f "bin/rmdb bench_db" | head -1)
python3 /mnt/c/Users/19026/db2026-x1/build/bench.py 20 0 &
P1=$!
python3 /mnt/c/Users/19026/db2026-x1/build/bench.py 18 1 &
P2=$!
sleep 12
top -b -n 1 -p $SRV | tail -1
wait $P1 $P2
kill $SRV 2>/dev/null
