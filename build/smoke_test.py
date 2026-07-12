#!/usr/bin/env python3
"""基本功能冒烟测试：DDL/DML/事务/并发写冲突"""
import socket
import sys
import time

HOST, PORT = "127.0.0.1", 8765

class Client:
    def __init__(self):
        self.sock = socket.create_connection((HOST, PORT), timeout=30)

    def sql(self, stmt):
        self.sock.sendall(stmt.encode())
        buf = b""
        while b"\x00" not in buf:
            chunk = self.sock.recv(8192)
            if not chunk:
                break
            buf += chunk
        return buf.split(b"\x00")[0].decode(errors="replace")

    def close(self):
        try:
            self.sock.sendall(b"exit")
        except OSError:
            pass
        self.sock.close()

def expect(name, got, contains=None, not_contains=None):
    ok = True
    if contains is not None and contains not in got:
        ok = False
    if not_contains is not None and not_contains in got:
        ok = False
    print(("PASS" if ok else "FAIL"), name, "->", repr(got[:120]))
    return ok

def main():
    c = Client()
    all_ok = True
    c.sql("drop table t1;")
    all_ok &= expect("create", c.sql("create table t1 (id int, name char(8), val float);"), not_contains="failure")
    all_ok &= expect("insert1", c.sql("insert into t1 values (1, 'a', 1.5);"), not_contains="failure")
    all_ok &= expect("insert2", c.sql("insert into t1 values (2, 'b', 2.5);"), not_contains="failure")
    all_ok &= expect("index", c.sql("create index t1(id);"), not_contains="failure")
    all_ok &= expect("select", c.sql("select * from t1 where id = 1;"), contains="a")
    all_ok &= expect("update", c.sql("update t1 set val = 9.5 where id = 1;"), not_contains="failure")
    all_ok &= expect("select2", c.sql("select val from t1 where id = 1;"), contains="9.5")
    all_ok &= expect("agg", c.sql("select count(*) as cnt from t1;"), contains="2")
    # 显式事务
    all_ok &= expect("begin", c.sql("begin;"), not_contains="failure")
    all_ok &= expect("txn insert", c.sql("insert into t1 values (3, 'c', 3.5);"), not_contains="failure")
    all_ok &= expect("commit", c.sql("commit;"), not_contains="failure")
    all_ok &= expect("select3", c.sql("select count(*) as cnt from t1;"), contains="3")
    # 回滚
    c.sql("begin;")
    c.sql("update t1 set val = 100.0 where id = 2;")
    c.sql("abort;")
    all_ok &= expect("rollback", c.sql("select val from t1 where id = 2;"), contains="2.5")

    # 并发写冲突：c2 开事务改 id=1 未提交，c3 改同一行应等待后 abort（或 c2 提交后 abort）
    c2, c3 = Client(), Client()
    c2.sql("begin;")
    c2.sql("update t1 set val = 11.0 where id = 1;")
    t0 = time.time()
    r = c3.sql("update t1 set val = 12.0 where id = 1;")
    waited = time.time() - t0
    all_ok &= expect("ww-conflict abort (waited %.3fs)" % waited, r, contains="abort")
    c2.sql("commit;")
    all_ok &= expect("c2 committed val", c.sql("select val from t1 where id = 1;"), contains="11")
    # c2 提交后, c3 新语句应能正常执行
    all_ok &= expect("c3 after", c3.sql("update t1 set val = 13.0 where id = 1;"), not_contains="failure")
    all_ok &= expect("final val", c.sql("select val from t1 where id = 1;"), contains="13")

    # set output_file off
    all_ok &= expect("output off", c.sql("set output_file off"), not_contains="failure")
    all_ok &= expect("select after off", c.sql("select count(*) as cnt from t1;"), contains="3")

    # join / order by / limit / delete
    c.sql("drop table t2;")
    c.sql("create table t2 (id int, tag char(4));")
    c.sql("insert into t2 values (1, 'x');")
    c.sql("insert into t2 values (3, 'y');")
    all_ok &= expect("join", c.sql("select t1.id, t2.tag from t1, t2 where t1.id = t2.id;"), contains="x")
    all_ok &= expect("orderby", c.sql("select id from t1 order by id desc limit 2;"), contains="3")
    all_ok &= expect("delete", c.sql("delete from t1 where id = 3;"), not_contains="failure")
    all_ok &= expect("after delete", c.sql("select count(*) as cnt from t1;"), contains="2")
    all_ok &= expect("group", c.sql("select d_sum from (select id as d_sum from t1 union select id as d_sum from t2) as u order by d_sum;"), not_contains="failure")

    c.close(); c2.close(); c3.close()
    print("ALL_OK" if all_ok else "SOME_FAILED")
    sys.exit(0 if all_ok else 1)

if __name__ == "__main__":
    main()
