#!/usr/bin/env python3
"""单连接语句延迟剖析"""
import socket, time

HOST, PORT = "127.0.0.1", 8765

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

s = connect()
sql(s, "set output_file off")
sql(s, "drop table lt;")
sql(s, "create table lt (id int, v float);")
sql(s, "create index lt(id);")
for i in range(100):
    sql(s, f"insert into lt values ({i}, 1.0);")

def timeit(name, stmts, n=200):
    t0 = time.time()
    for i in range(n):
        for st in stmts(i):
            sql(s, st)
    dt = (time.time() - t0) / n * 1000
    print(f"{name}: {dt:.3f} ms/iter")

timeit("select point", lambda i: [f"select v from lt where id = {i % 100};"])
timeit("update point", lambda i: [f"update lt set v = 2.0 where id = {i % 100};"])
timeit("insert", lambda i: [f"insert into lt values ({1000+i}, 3.0);"])
timeit("begin+select+commit", lambda i: ["begin;", f"select v from lt where id = {i % 100};", "commit;"])
timeit("noop begin/commit", lambda i: ["begin;", "commit;"])
s.close()
