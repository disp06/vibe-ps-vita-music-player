#!/usr/bin/env python3
"""Tiny ICY-style radio server for testing the Vibe raw stream client.
Serves an endless stream of pseudo-audio with ICY metadata every metaint bytes."""
import socket, sys, threading, time

def handle(c):
    req = b""
    while b"\r\n\r\n" not in req:
        d = c.recv(4096)
        if not d:
            return
        req += d
    line = req.split(b"\r\n")[0].decode()
    print("request line:", line)
    chunked = " /chunked" in line
    if chunked:
        c.sendall(b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Type: audio/mpeg\r\n\r\n")
        payload = bytes((i * 7 + 13) & 0xFF for i in range(100))
        try:
            while True:
                c.sendall(b"%x\r\n" % len(payload) + payload + b"\r\n")
                time.sleep(0.004)
        except OSError:
            pass
        return
    hdr = "ICY 200 OK\r\nicy-notice1:<BR>This stream requires a player<BR>\r\n" \
          "icy-name:Test Radio\r\nicy-metaint:512\r\nContent-Type: audio/mpeg\r\n\r\n"
    c.sendall(hdr.encode())
    title = b"StreamTitle='Test Artist - Test Song';"
    meta_body = (title + b" " * 400)[: (len(title) + 399) // 16 * 16]  # must be a multiple of 16
    meta = bytes([len(meta_body) // 16]) + meta_body
    n = 0
    payload = bytes((i * 7 + 13) & 0xFF for i in range(512))
    try:
        while True:
            c.sendall(payload)
            n += len(payload)
            if n % 512 == 0:
                c.sendall(meta)
            time.sleep(0.005)
    except OSError:
        pass

def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8099
    s = socket.socket()
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("127.0.0.1", port))
    s.listen(4)
    print("icy server on", port)
    while True:
        c, _ = s.accept()
        threading.Thread(target=handle, args=(c,), daemon=True).start()

main()
