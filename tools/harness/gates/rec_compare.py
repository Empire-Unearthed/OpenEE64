"""The Empire Earth build's replay of a recording against the recording itself (rec_convert.py's
.rng: game clock, random state after each step that moved the clock).   rec_compare.py <NAME.rng> <the build's sync log>
The build's sync log (EE_TEST_SYNC, EETestFixture.cpp) has the random seed at the start of every physics tick: the
state after the tick before. The two are lined up on the first value they share, then compared in order."""
import sys
rec = [l.split() for l in open(sys.argv[1])]
b = []
retail = sys.argv[2].endswith('pt_trace.txt')   # the retail harness's per-tick trace: its seed is one draw on (EEPhysics::Tick's own)
for l in open(sys.argv[2]):
    q = l.split()
    if retail and len(q) >= 3 and q[0].isdigit():
        b.append((int(q[0]), q[1].lower(), int(q[2])))
    elif not retail and len(q) >= 4:
        b.append((int(q[0]), q[2].lower(), int(q[3])))
if retail:
    for r in rec:
        r[1] = '%08x' % ((int(r[1], 16) * 0x343fd + 0x269ec3) % 0x80000000)
if not b:
    sys.exit('the build recorded no ticks')
rs = [r[1] for r in rec]
try:
    i0 = rs.index(b[0][1])
except ValueError:
    sys.exit("the build's first random state %s (tick %d) is not in the recording" % (b[0][1], b[0][0]))
n = min(len(rec) - i0, len(b))
# (the recording has the state before a turn's inputs run, the build's sync line the state after them: an input that
# draws shows as ONE differing line, the next again the same. A difference that stays is the real one)
diff = [k for k in range(n) if rs[i0 + k] != b[k][1]]
single = [k for k in diff if k + 1 < n and rs[i0 + k + 1] == b[k + 1][1]]
bad = next((k for k in diff if k not in set(single)), None)
print('recording: %d steps; build: %d ticks (%d..%d); lined up at recording clock %s; %d compared (to clock %s = %.0f s)' % (
    len(rec), len(b), b[0][0], b[-1][0], rec[i0][0], n, rec[i0 + n - 1][0], int(rec[i0 + n - 1][0]) / 1000))
if bad is None:
    print('  random state identical over all compared ticks (%d single lines where the inputs of a turn drew)' % len(single))
else:
    print('  random state first differs at build tick %d = recording clock %s (%.1f s)' % (b[bad][0], rec[i0 + bad][0], int(rec[i0 + bad][0]) / 1000))
    for k in range(max(0, bad - 2), min(n, bad + 3)):
        print('    tick %6d clock %8s  recording %s | build %s (units %d)' % (b[k][0], rec[i0 + k][0], rs[i0 + k], b[k][1], b[k][2]))
