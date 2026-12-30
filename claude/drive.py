#!/usr/bin/env python3
# Used by run.sh: starts each test app in the Mac and collects its results.
import os, subprocess, sys, time

K = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cputest')
OUT = os.environ['OUT']
# Icon positions in the zoomed "Tests" window at 1280x960: the apps are in name
# order, six to a row, the first place of the first row left empty.
APPS = sorted(f for f in os.listdir(OUT) if f.endswith('.bin'))
ICONS = {f[:-4]: (68 + 128 * (i % 6), 170 + 128 * (i // 6))
         for i, f in enumerate(APPS, 1)}
pid = subprocess.check_output(['pgrep', '-u', 'macemutest', '-x', 'naga68k']).split()[0].decode()

def x(*args):
    subprocess.run(['xdotool', *map(str, args)], check=True)

def reader(name, *mode):
    # The Mac's RAM block is far smaller than the 32 MiB the readers look for.
    code = open(f'{K}/{name}.py').read().replace(
        'b - a < 32 << 20', 'not 4 << 20 <= b - a <= 256 << 20')
    r = subprocess.run([sys.executable, '-c', code, pid, *mode], capture_output=True, text=True)
    return r.stdout.strip(), r.stderr.strip()

def wait(name, want, secs):
    for _ in range(secs):
        time.sleep(1)
        st = reader(name, 'status')[0]
        if st == want:
            break
    return st

for name in sys.argv[1:]:
    x('mousemove', *ICONS[name]); time.sleep(1)
    for _ in range(2):
        x('mousedown', 1); time.sleep(0.1); x('mouseup', 1); time.sleep(0.1)
    st = wait(name, 'DON1', 90)
    if st != 'DON1':
        subprocess.run(['import', '-window', 'root', f'{OUT}/{name}.png'])
        print(f'== {name}: NOT DONE (status {st!r}), stopping')
        break
    out, err = reader(name)
    reader(name, 'go')
    if name == 'cputest' and wait(name, 'DON2', 15) == 'DON2':
        out, err = reader(name)
        reader(name, 'go')
    open(f'{OUT}/res-{name}.txt', 'w').write(out + '\n' + err)
    lines = out.splitlines()
    bad = [line for line in lines if line.startswith('BAD')]
    print(f'== {name}: {len(lines)} lines, {len(bad)} BAD')
    print('\n'.join(bad[:12]))
    if err:
        print(err[-300:])
    time.sleep(6)
