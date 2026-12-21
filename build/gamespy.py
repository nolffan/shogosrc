#!/usr/bin/env python3
"""GameSpy "version 1" master-server tools for the modern build (M-18).

  build/gamespy.py list [master[:port]] [gamename] [key]
      Ask a master for its server list, as a browser does: TCP (port 28900),
      answer the master's \\secure\\ challenge with the game's key (or the
      key given, to see if the master checks it), then \\list\\cmp\\.
      Prints each server as address:port. Read only.
      Default master: master.333networks.com; default game: shogo.

  build/gamespy.py status host:port
      Send \\status\\ to a game server over UDP and print the reply (the
      dedicated server answers on its game port).

  build/gamespy.py stub [--udp 27900] [--tcp 28900] [--seconds N]
      A local master, for tests without the Internet. It answers each
      heartbeat with \\secure\\<challenge>, checks the \\validate\\ that comes
      back (game key from KEYS), then asks the server \\status\\, and gives
      the servers that passed to a `list` request. It prints a line for each
      event and stops after --seconds (default 120).

Shogo reports as "shogo" (the dedicated server's string table,
src/Shogo/ShogoServ/CoolServ.rc: IDS_SPYGAMENAME), with the key below
(IDS_SPYGAMEKEY) and \\gamever\\ "shogo 2.2" (IDS_SPYGAMEVER). The same
tool is in blood2src (B-10), for Blood II ("blood2").
"""
import os
import select
import socket
import sys
import time

KEYS = {"shogo": "MQMhRK"}
DEFAULT_MASTER = "master.333networks.com"
DIGITS = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"


def validate(challenge, key):
    """The answer to a master's \\secure\\ challenge (the GameSpy SDK's
    gs_encrypt then gs_encode): an RC4 key schedule with the game key, a
    keystream that each challenge byte moves on, XOR, then base64."""
    state = list(range(256))
    j = 0
    for i in range(256):
        j = (j + state[i] + key[i % len(key)]) & 0xFF
        state[i], state[j] = state[j], state[i]
    a = b = 0
    mixed = bytearray()
    for c in challenge:
        a = (a + c + 1) & 0xFF
        x = state[a]
        b = (b + x) & 0xFF
        y = state[b]
        state[a], state[b] = y, x
        mixed.append(c ^ state[(x + y) & 0xFF])
    while len(mixed) % 3:
        mixed.append(0)
    out = bytearray()
    for i in range(0, len(mixed), 3):
        p, q, r = mixed[i], mixed[i + 1], mixed[i + 2]
        out += bytes((DIGITS[p >> 2], DIGITS[((p & 3) << 4) | (q >> 4)],
                      DIGITS[((q & 15) << 2) | (r >> 6)], DIGITS[r & 63]))
    return out.decode()


def keyvalues(data):
    """\\k\\v\\k\\v... -> dict (first value of each key)."""
    parts = data.split("\\")[1:]
    kv = {}
    for i in range(0, len(parts) - 1, 2):
        kv.setdefault(parts[i], parts[i + 1])
    return kv


def hostport(s, port):
    if ":" in s:
        h, p = s.rsplit(":", 1)
        return h, int(p)
    return s, port


def cmd_list(argv):
    master, port = hostport(argv[0] if argv else DEFAULT_MASTER, 28900)
    game = argv[1] if len(argv) > 1 else "shogo"
    key = argv[2] if len(argv) > 2 else KEYS.get(game)
    if not key:
        sys.exit("no key for %s" % game)
    s = socket.create_connection((master, port), timeout=15)
    hello = s.recv(512).decode("latin1")
    print("master says:", hello)
    challenge = keyvalues(hello).get("secure", "")
    s.sendall(("\\gamename\\%s\\gamever\\2.2\\location\\0\\validate\\%s\\final\\"
               "\\queryid\\1.1\\" % (game, validate(challenge.encode(), key.encode()))).encode())
    s.sendall(("\\list\\cmp\\gamename\\%s\\final\\" % game).encode())
    data = b""
    try:
        while not data.endswith(b"\\final\\"):
            d = s.recv(4096)
            if not d:
                break
            data += d
    except socket.timeout:
        print("(no more data after 15 s)")
    s.close()
    if data.startswith(b"\\"):
        print("master answers:", data.decode("latin1"))
        return 1 if b"error" in data else 0
    body = data[:-len(b"\\final\\")] if data.endswith(b"\\final\\") else data
    n = len(body) // 6
    print("%d server(s) for %s (%d bytes%s)" % (n, game, len(data),
          ", ends with \\final\\" if data.endswith(b"\\final\\") else ", no \\final\\"))
    for i in range(n):
        e = body[6 * i:6 * i + 6]
        print("  %d.%d.%d.%d:%d" % (e[0], e[1], e[2], e[3], e[4] << 8 | e[5]))
    return 0


def cmd_status(argv):
    host, port = hostport(argv[0], 27888)
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(3)
    s.sendto(b"\\status\\", (host, port))
    try:
        while True:
            d, a = s.recvfrom(8192)
            print("%s:%d: %s" % (a[0], a[1], d.decode("latin1")))
            if b"\\final\\" in d:
                return 0
    except socket.timeout:
        print("(no answer)")
        return 1


def cmd_stub(argv):
    udp_port, tcp_port, seconds = 27900, 28900, 120
    i = 0
    while i < len(argv):
        if argv[i] == "--udp":
            udp_port = int(argv[i + 1]); i += 2
        elif argv[i] == "--tcp":
            tcp_port = int(argv[i + 1]); i += 2
        elif argv[i] == "--seconds":
            seconds = int(argv[i + 1]); i += 2
        else:
            sys.exit("stub: unknown argument " + argv[i])
    u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    u.bind(("0.0.0.0", udp_port))
    t = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    t.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    t.bind(("0.0.0.0", tcp_port))
    t.listen(4)
    pending = {}   # (addr, port) -> (game, challenge)
    listed = {}    # (addr, queryport) -> game
    end = time.time() + seconds
    print("stub: UDP %d, TCP %d, for %d s" % (udp_port, tcp_port, seconds), flush=True)
    while time.time() < end:
        r, _, _ = select.select([u, t], [], [], 1)
        if u in r:
            d, a = u.recvfrom(8192)
            text = d.decode("latin1")
            kv = keyvalues(text)
            print("stub: from %s:%d: %s" % (a[0], a[1], text), flush=True)
            if "heartbeat" in kv:
                game = kv.get("gamename", "")
                if kv.get("statechanged") == "2":
                    listed.pop((a[0], a[1]), None)
                    print("stub: %s:%d left the list" % a, flush=True)
                    continue
                challenge = os.urandom(3).hex().upper()
                pending[a] = (game, challenge)
                u.sendto(("\\secure\\%s" % challenge).encode(), a)
            elif "validate" in kv and a in pending:
                game, challenge = pending.pop(a)
                want = validate(challenge.encode(), KEYS.get(game, "").encode())
                ok = kv["validate"] == want
                print("stub: validate from %s:%d %s" % (a[0], a[1], "OK" if ok else
                      "WRONG (want %s)" % want), flush=True)
                if ok:
                    listed[a] = game
                    u.sendto(b"\\status\\", a)
        if t in r:
            c, a = t.accept()
            c.settimeout(5)
            challenge = os.urandom(3).hex().upper()
            c.sendall(("\\basic\\\\secure\\%s" % challenge).encode())
            req = b""
            try:
                while b"\\list\\" not in req or not req.endswith(b"\\final\\"):
                    d = c.recv(1024)
                    if not d:
                        break
                    req += d
            except socket.timeout:
                pass
            kv = keyvalues(req.decode("latin1"))
            game = kv.get("gamename", "")
            ok = kv.get("validate") == validate(challenge.encode(), KEYS.get(game, "").encode())
            print("stub: list request from %s:%d for %s, validate %s" % (a[0], a[1], game,
                  "OK" if ok else "WRONG"), flush=True)
            if ok:
                out = b""
                for (h, p), g in listed.items():
                    if g == game:
                        out += socket.inet_aton(h) + bytes((p >> 8, p & 0xFF))
                c.sendall(out + b"\\final\\")
            else:
                c.sendall(b"\\error\\validate\\final\\")
            c.close()
    print("stub: done; listed: %s" % ", ".join("%s:%d" % k for k in listed), flush=True)
    return 0


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("list", "status", "stub"):
        print(__doc__)
        return 2
    return {"list": cmd_list, "status": cmd_status, "stub": cmd_stub}[sys.argv[1]](sys.argv[2:])


if __name__ == "__main__":
    sys.exit(main())
