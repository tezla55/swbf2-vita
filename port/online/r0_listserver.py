#!/usr/bin/env python3
import argparse, hashlib, hmac, os, random, socket, struct, time

M = b'R0L1'
TTL, MAXPEERS, MAXPERIP = 150.0, 2000, 16
RATE, BURST = 96 * 1024, 192 * 1024
OPS = {ord('c'): 5, ord('r'): 2, ord('q'): 3, ord('a'): 60, ord('p'): 20}

class Peer:
    __slots__ = ('token', 'id', 'addr', 'role', 't', 'local', 'pairs', 'tok', 'tt')

class Server:
    def __init__(self, port=3655, relay=True, log=False, bind='0.0.0.0'):
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 20)
        self.s.bind((bind, port)); self.s.settimeout(1.0)
        self.port = self.s.getsockname()[1]
        self.relay, self.log, self.secret = relay, log, os.urandom(16)
        self.byid, self.byaddr, self.ops, self.tick, self.n = {}, {}, {}, 0.0, dict(q=0, relay=0, drop=0)
        self.run = True

    def cookie(self, a, back=0):
        e = int(time.time() // 600) - back
        return hmac.new(self.secret, ('%s:%d:%d' % (a[0], a[1], e)).encode(), hashlib.sha256).digest()[:8]

    def send(self, a, t, b=b''):
        try: self.s.sendto(M + t + b, a)
        except OSError: pass

    def allowed(self, a, t, now):
        lim = OPS.get(t)
        if not lim: return True
        k = (a, t); n, t0 = self.ops.get(k, (0, now))
        if now - t0 >= 1: n, t0 = 0, now
        self.ops[k] = (n + 1, t0)
        return n < lim

    def forget(self, p):
        self.byid.pop(p.id, None); self.byaddr.pop(p.addr, None)
        for q in p.pairs:
            if q in self.byid: self.byid[q].pairs.pop(p.id, None)

    def expire(self, now):
        for p in [p for p in self.byid.values() if now - p.t > TTL]: self.forget(p)
        self.ops = {k: v for k, v in self.ops.items() if now - v[1] < 5}
        if self.log and (self.byid or self.n['q']):
            print('%s hosts=%d players=%d %s' % (time.strftime('%F %T'), sum(p.role for p in self.byid.values()), len(self.byid), self.n), flush=True)

    def handle(self, d, a, now):
        if len(d) < 13 or d[:4] != M: return
        t, b = d[4], d[13:]
        if not self.allowed(a, t, now): self.n['drop'] += 1; return
        if t == ord('c'):
            if len(d) >= 37: self.send(a, b'C', self.cookie(a))
            return
        ck = d[5:13]
        if not (hmac.compare_digest(ck, self.cookie(a)) or hmac.compare_digest(ck, self.cookie(a, 1))):
            return
        p = self.byaddr.get(a)
        if t == ord('r') and len(b) >= 19:
            want, tok = struct.unpack('>I', b[7:11])[0], b[11:19]
            old = self.byid.get(want)
            if not p and old and hmac.compare_digest(old.token, tok):
                self.byaddr.pop(old.addr, None); old.addr = a; self.byaddr[a] = p = old
            if not p:
                if len(self.byid) >= MAXPEERS or sum(1 for x in self.byaddr if x[0] == a[0]) >= MAXPERIP: return
                p = Peer(); p.addr, p.pairs, p.tok, p.tt = a, {}, BURST, now
                p.token, p.id = tok, want if 2 <= want < 131070 and not old else 0
                while not p.id or p.id in self.byid: p.id = random.SystemRandom().randrange(2, 131070)
                self.byid[p.id] = p; self.byaddr[a] = p
            p.t, p.role, p.local = now, 1 if b[0] == 1 else 0, b[1:7]
            self.send(a, b'R', struct.pack('>I', p.id) + socket.inet_aton(a[0]) + struct.pack('>H', a[1]))
            return
        if not p: return
        p.t = now
        if t == ord('q') and 5 <= len(b) <= 64:
            self.n['q'] += 1
            for h in self.byid.values():
                if h.role and h is not p: self.send(h.addr, b'Q', struct.pack('>I', p.id) + b)
        elif t == ord('a') and p.role and 9 <= len(b) <= 300:
            c = self.byid.get(struct.unpack('>I', b[:4])[0])
            if c: self.send(c.addr, b'A', struct.pack('>I', p.id) + b[4:])
        elif t == ord('p') and len(b) >= 4:
            q = self.byid.get(struct.unpack('>I', b[:4])[0])
            if not q or q is p or not (q.role or q.id in p.pairs): return
            if q.id not in p.pairs and len(p.pairs) >= 256: return
            key = p.pairs.get(q.id) or os.urandom(8)
            p.pairs[q.id] = q.pairs[p.id] = key
            same = p.addr[0] == q.addr[0]
            for x, y in ((p, q), (q, p)):
                self.send(x.addr, b'P', struct.pack('>I', y.id) + key + socket.inet_aton(y.addr[0])
                          + struct.pack('>H', y.addr[1]) + (y.local if same else bytes(6)))
        elif t == ord('f') and self.relay and 8 < len(b) <= 1100:
            q = self.byid.get(struct.unpack('>I', b[:4])[0])
            if not q or q.id not in p.pairs: self.send(a, b'U', b[:4]); return
            p.tok = min(BURST, p.tok + (now - p.tt) * RATE); p.tt = now
            if p.tok < len(b): self.n['drop'] += 1; return
            p.tok -= len(b); self.n['relay'] += 1
            self.send(q.addr, b'F', struct.pack('>I', p.id) + b[4:])
        elif t == ord('x'):
            self.forget(p)

    def serve(self):
        while self.run:
            now = time.monotonic()
            if now - self.tick > 10: self.tick = now; self.expire(now)
            try: d, a = self.s.recvfrom(2048)
            except socket.timeout: continue
            except OSError: continue
            self.handle(d, a, time.monotonic())

if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('--port', type=int, default=3655)
    ap.add_argument('--no-relay', action='store_true'); ap.add_argument('--log', action='store_true')
    o = ap.parse_args(); Server(o.port, not o.no_relay, o.log).serve()
