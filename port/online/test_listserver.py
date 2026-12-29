import socket,struct,threading,time
from r0_listserver import Server
s=Server(0,bind='127.0.0.1'); threading.Thread(target=s.serve,daemon=True).start()
class C:
    def __init__(c): c.s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); c.s.bind(('127.0.0.1',0)); c.s.settimeout(.4); c.k=bytes(8); c.tok=__import__('os').urandom(8)
    def tx(c,t,b=b''): c.s.sendto(b'R0L1'+t+c.k+b,('127.0.0.1',s.port))
    def rx(c):
        try: d=c.s.recv(2048); return d[4:5],d[5:]
        except socket.timeout: return None
    def reg(c,role):
        c.tx(b'c',bytes(24)); t,b=c.rx(); assert t==b'C'; c.k=b
        c.tx(b'r',bytes([role])+bytes([192,168,0,9])+struct.pack('>H',777)+getattr(c,'id',bytes(4))+c.tok); t,b=c.rx(); assert t==b'R'; c.id=b[:4]
h,p,z=C(),C(),C()
p.tx(b'q',b'12345678'); assert p.rx() is None, 'no cookie'
h.tx(b'c'); assert h.rx() is None, 'short cookie request'
h.reg(1); p.reg(0); z.reg(0)
p.tx(b'q',b'\0findpacket'); assert h.rx()==(b'Q',p.id+b'\0findpacket'); assert z.rx() is None
h.tx(b'a',p.id+b'\1foundpacket'); assert p.rx()==(b'A',h.id+b'\1foundpacket')
p.tx(b'f',h.id+b'\0\0\0\0early'); assert h.rx() is None, 'relay before introduction'; assert p.rx()==(b'U',h.id)
p.tx(b'p',z.id); assert z.rx() is None, 'player to player'
p.tx(b'p',h.id); a=p.rx(); b=h.rx(); assert a[0]==b[0]==b'P' and a[1][:4]==h.id and b[1][:4]==p.id and a[1][4:12]==b[1][4:12] and a[1][18:22]==bytes([192,168,0,9])
p.tx(b'f',h.id+b'\0\0\0\0data'); assert h.rx()==(b'F',p.id+b'\0\0\0\0data')
z.tx(b'f',h.id+b'\0\0\0\0data'); assert h.rx() is None, 'stranger'; assert z.rx()==(b'U',h.id)
i=p.id; p.s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); p.s.settimeout(.4); p.reg(0); assert p.id==i, 'number kept after the port moved'
z2=C(); z2.id=i; z2.reg(0); assert z2.id!=i, 'number stolen'
for i in range(400): p.tx(b'f',h.id+bytes(1000))
while h.rx(): pass
n=s.n['relay']; assert 150<n<260 and s.n['drop']>100, s.n
h.tx(b'x'); time.sleep(.2); p.tx(b'q',b'\0findpacket'); assert h.rx() is None
z.s.sendto(b'junk'*10,('127.0.0.1',s.port)); z.tx(b'f'); z.tx(b'p',b'1'); z.tx(b'r'); z.reg(0)
print('server tests passed, relay burst let through',n)
