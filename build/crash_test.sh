#!/bin/bash
# kill -9 崩溃恢复一致性测试
set -e
BIN=/mnt/c/Users/19026/db2026-x1/build/bin/rmdb
cd ~
rm -rf crash_db crash.log
$BIN crash_db > crash.log 2>&1 &
sleep 2
# 跑 8 秒压测（后台），期间直接 kill -9
python3 /mnt/c/Users/19026/db2026-x1/build/bench.py 8 > bench_out.txt 2>&1 &
BENCH_PID=$!
sleep 6
SRV_PID=$(pgrep -f "bin/rmdb crash_db" | head -1)
kill -9 $SRV_PID
wait $BENCH_PID 2>/dev/null || true
echo "--- bench output (server killed mid-run) ---"
cat bench_out.txt || true
# 重启并检查一致性
$BIN crash_db >> crash.log 2>&1 &
sleep 5
python3 - <<'EOF'
import socket
def connect():
    s = socket.create_connection(("127.0.0.1", 8765), timeout=60)
    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    return s
def sql(sock, stmt):
    sock.sendall(stmt.encode())
    buf = b""
    while b"\x00" not in buf:
        c = sock.recv(8192)
        if not c: raise ConnectionError
        buf += c
    return buf.split(b"\x00")[0].decode(errors="replace")
def first_int(text):
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("|"):
            v = line.strip("|").strip()
            try: return int(float(v))
            except ValueError: pass
    return None
s = connect()
sql(s, "set output_file off")
bad = 0
for d in range(20):
    n = first_int(sql(s, f"select next_o_id from dist where d_id = {d};"))
    c = first_int(sql(s, f"select count(*) as c from ord where d_id = {d};"))
    if n is None or c is None or n - 1 != c:
        bad += 1
        print(f"MISMATCH d={d} next_o_id={n} count={c}")
print("CONSISTENT" if bad == 0 else f"INCONSISTENT ({bad} districts)")
s.close()
EOF
pkill -f "bin/rmdb" || true
