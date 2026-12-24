# A pretend NetBIOS name server, for run_shares_tests.sh: FAKENAS is at
# 127.0.0.9 (the answer to a name query, broadcast on port 137).
import socket, struct, sys
s=socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR,1); s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST,1)
s.bind(('0.0.0.0',137))
while True:
    q,a=s.recvfrom(600)
    name=''.join(chr(((q[13+i*2]-65)<<4)|(q[14+i*2]-65)) for i in range(15)).strip()
    if name!='FAKENAS': continue
    r=q[:2]+b'\x85\x00\x00\x00\x00\x01\x00\x00\x00\x00'+q[12:46]+b'\x00\x20\x00\x01'+struct.pack('>I',300)+b'\x00\x06\x00\x00'+bytes([127,0,0,9])
    s.sendto(r,a)
