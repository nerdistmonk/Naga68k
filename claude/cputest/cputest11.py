import struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KCPUB'; N = 4
def find():
    with open(f'/proc/{pid}/maps') as m, open(f'/proc/{pid}/mem', 'rb', 0) as mem:
        for line in m:
            a, b = (int(x, 16) for x in line.split()[0].split('-'))
            if 'rw' not in line.split()[1] or b - a < 32 << 20: continue
            mem.seek(a); data = mem.read(b - a)
            i = data.find(TAG)
            if i >= 0: return a + i
addr = find()
if addr is None: print('none'); sys.exit(1)
with open(f'/proc/{pid}/mem', 'r+b', 0) as mem:
    mem.seek(addr); blk = mem.read(32 + 4 * N)
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
R = struct.unpack(f'>{N}I', blk[32:32 + 4 * N])
bad = 0
for i, (name, want) in enumerate((
        ('recorded PC - RTE address', 0), ('format/vector word', 0x38),
        ('bytes on stack', 16), ('bad format word', 0x4000))):
    bad += R[i] != want
    print(f"{'ok ' if R[i] == want else 'BAD'} {name:34s} got {R[i]:#x} want {want:#x}")
print('bad', bad)
