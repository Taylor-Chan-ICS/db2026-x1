#!/bin/bash
BIN=/mnt/c/Users/19026/db2026-x1/build/bin/rmdb
cd ~
ulimit -c unlimited
rm -rf bench_db server.log /tmp/core.*
$BIN bench_db > server.log 2>&1 &
sleep 2
python3 /mnt/c/Users/19026/db2026-x1/build/bench.py 30
sleep 1
if ls /tmp/core.* > /dev/null 2>&1; then
  CORE=$(ls /tmp/core.* | head -1)
  gdb -batch -ex "bt" -ex "info threads" $BIN $CORE 2>/dev/null | head -60
else
  echo "NO_CORE (server alive: $(pgrep -f 'bin/rmdb bench_db' | wc -l))"
fi
pkill -f "bin/rmdb" 2>/dev/null || true
