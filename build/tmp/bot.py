import socket, time, sys
s=socket.create_connection(("127.0.0.1",7777)); s.settimeout(0.05)
def send(l): s.sendall((l+"\n").encode())
def drain():
    try:
        while s.recv(65536): pass
    except Exception: pass
send("REGISTER botanim segreta123 bot@example.com "+"ef"*32); time.sleep(0.5); drain()
send("LOGIN botanim segreta123"); time.sleep(0.8); drain()
end=time.time()+float(sys.argv[1])
d=2
while time.time()<end:
    for _ in range(4):
        send("MOVE %d"%d); time.sleep(0.17); drain()
    d = 3 if d==2 else 2
send("QUIT")
