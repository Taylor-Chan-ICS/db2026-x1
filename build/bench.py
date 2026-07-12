#!/usr/bin/env python3
"""迷你 TPCC 风格压测：多连接、显式事务、热点行更新 + 插入 + 索引点查"""
import socket
import threading
import time
import random
import sys

HOST, PORT = "127.0.0.1", 8765
THREADS = 8
DURATION = int(sys.argv[1]) if len(sys.argv) > 1 else 15
PROC_ID = int(sys.argv[2]) if len(sys.argv) > 2 else 0  # 多进程时区分 oid 空间；>0 跳过建表
DISTRICTS = 20  # 热点行数量

def connect():
    s = socket.create_connection((HOST, PORT))
    s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    return s

def sql(sock, stmt):
    sock.sendall(stmt.encode())
    buf = b""
    while b"\x00" not in buf:
        chunk = sock.recv(8192)
        if not chunk:
            raise ConnectionError
        buf += chunk
    return buf.split(b"\x00")[0].decode(errors="replace")

def setup():
    s = connect()
    sql(s, "set output_file off")
    sql(s, "drop table dist;")
    sql(s, "drop table ord;")
    sql(s, "create table dist (d_id int, next_o_id int, ytd float);")
    sql(s, "create index dist(d_id);")
    sql(s, "create table ord (o_id int, d_id int, amount float);")
    sql(s, "create index ord(o_id);")
    for i in range(DISTRICTS):
        sql(s, f"insert into dist values ({i}, 1, 0.0);")
    s.close()

results = []
lock = threading.Lock()

def worker(tid):
    s = connect()
    sql(s, "set output_file off")
    ok = aborted = 0
    rng = random.Random(tid)
    base = (PROC_ID * 100 + tid) * 10_000_000
    n = 0
    end = time.time() + DURATION
    while time.time() < end:
        d = rng.randrange(DISTRICTS)
        n += 1
        oid = base + n
        stmts = [
            "begin;",
            f"select next_o_id from dist where d_id = {d};",
            f"update dist set next_o_id = next_o_id +1 where d_id = {d};",
            f"insert into ord values ({oid}, {d}, {rng.random()*100:.2f});",
            f"select amount from ord where o_id = {oid};",
            "commit;",
        ]
        try:
            failed = False
            for st in stmts:
                r = sql(s, st)
                if "abort" in r or "failure" in r:
                    failed = True
                    break  # 事务已被服务器回滚，停止发送后续语句
            if failed:
                aborted += 1
            else:
                ok += 1
        except ConnectionError:
            break
    with lock:
        results.append((ok, aborted))
    s.close()

def main():
    if PROC_ID == 0:
        setup()
    else:
        time.sleep(1.5)  # 等待 0 号进程建表
    threads = [threading.Thread(target=worker, args=(i,)) for i in range(THREADS)]
    t0 = time.time()
    for t in threads: t.start()
    for t in threads: t.join()
    dt = time.time() - t0
    ok = sum(r[0] for r in results)
    ab = sum(r[1] for r in results)
    total = ok + ab
    print(f"duration={dt:.1f}s committed={ok} aborted={ab} "
          f"abort_rate={ab/max(total,1)*100:.2f}% txn/s={ok/dt:.1f} tpm={ok/dt*60:.0f}")

if __name__ == "__main__":
    main()
