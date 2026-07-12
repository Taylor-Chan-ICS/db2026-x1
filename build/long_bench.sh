#!/bin/bash
BIN=/mnt/c/Users/19026/db2026-x1/build/bin/rmdb
cd ~
rm -rf bench_db server.log
$BIN bench_db > server.log 2>&1 &
sleep 2
SRV=$(pgrep -f "bin/rmdb bench_db" | head -1)
python3 /mnt/c/Users/19026/db2026-x1/build/bench.py 60 &
BENCH=$!
for i in 1 2 3 4 5 6; do
  sleep 10
  RSS=$(ps -o rss= -p $SRV)
  echo "t=$((i*10))s rss_gb=$(echo "scale=3; $RSS/1048576" | bc)"
done
wait $BENCH
kill $SRV 2>/dev/null || true
