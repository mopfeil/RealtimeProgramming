#!/usr/bin/env python3
"""ex26 echo server: UDP and TCP echo of 16-byte messages on one port.

Used by the C client rtt_client.c (inter-language IPC on one host) and by the
ESP32 in Wokwi for VS Code (ex25_remote_echo, via host.wokwi.internal).

    python3 echo_server.py [port]          (default 5005)
    python3 echo_server.py --unix /tmp/ex26.sock

UDP: every datagram is sent back unchanged (one datagram = one message).
TCP: a byte stream has no message boundaries, so the server collects exactly
16 bytes (fixed-length framing) before it answers.
"""
import os
import selectors
import socket
import sys

MSG = 16
sel = selectors.DefaultSelector()


def serve_stream(conn):
    conn.setblocking(False)
    sel.register(conn, selectors.EVENT_READ, bytearray())


def on_stream(conn, buf):
    try:
        data = conn.recv(4096)
    except ConnectionError:
        data = b""
    if not data:
        sel.unregister(conn)
        conn.close()
        return
    buf += data
    while len(buf) >= MSG:          # answer complete messages only
        conn.sendall(bytes(buf[:MSG]))
        del buf[:MSG]


def main():
    if len(sys.argv) > 2 and sys.argv[1] == "--unix":
        path = sys.argv[2]
        if os.path.exists(path):
            os.unlink(path)
        lst = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        lst.bind(path)
        lst.listen()
        sel.register(lst, selectors.EVENT_READ, "listen")
        print(f"echo server: Unix stream socket {path}")
    else:
        port = int(sys.argv[1]) if len(sys.argv) > 1 else 5005
        udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        udp.bind(("0.0.0.0", port))
        sel.register(udp, selectors.EVENT_READ, "udp")
        lst = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        lst.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        lst.bind(("0.0.0.0", port))
        lst.listen()
        sel.register(lst, selectors.EVENT_READ, "listen")
        print(f"echo server: UDP and TCP port {port}")
    sys.stdout.flush()
    while True:
        for key, _ in sel.select():
            s, tag = key.fileobj, key.data
            if tag == "udp":
                data, peer = s.recvfrom(2048)
                s.sendto(data, peer)
            elif tag == "listen":
                conn, peer = s.accept()
                print("connection from", peer or "unix socket")
                sys.stdout.flush()
                serve_stream(conn)
            else:
                on_stream(s, tag)


if __name__ == "__main__":
    main()
