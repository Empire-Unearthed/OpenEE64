"""TEST ONLY: compare two sync logs (the game's EE_TEST_SYNC file: EETestFixture.cpp), tick by tick.

  python -I tools/harness/differential/sync_compare.py A B [--context N]

A, B: sync.log files (plain or .gz) of two runs of the same game set-up (same seed, PT rate and lobby), from any two
builds: Windows, Linux, macOS. A line is

  <ticks done> <current tick> <random seed> <units> <checksum> <continents> <inputs> <lead>

and two builds that play the same game write the same first six columns on every line (the last two are wall-clock
timing and are only reported). Prints the number of common ticks and the first tick each column differs at, with the
lines around it. Exit status: 0 identical over the common ticks, 1 different, 2 not comparable.
"""
import argparse
import gzip
import sys

COLUMNS = ['ticks done', 'current tick', 'random seed', 'units', 'checksum', 'continents']


def read(path):
    with (gzip.open(path, 'rt') if str(path).endswith('.gz') else open(path)) as f:
        rows = [l.split() for l in f if l.strip()]
    return [r for r in rows if len(r) >= 8]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('--context', type=int, default=2)
    a = ap.parse_args()
    A, B = read(a.a), read(a.b)
    n = min(len(A), len(B))
    if not n or A[0][0] != B[0][0]:
        print('NOT COMPARABLE: %d and %d lines, first ticks %s and %s' % (len(A), len(B), A[0][0] if A else '-',
                                                                         B[0][0] if B else '-'))
        return 2
    print('%d common ticks (%s..%s); A has %d, B has %d' % (n, A[0][0], A[n - 1][0], len(A), len(B)))
    first = None
    for k, name in enumerate(COLUMNS):
        at = next((i for i in range(n) if A[i][k] != B[i][k]), None)
        print('  %-13s %s' % (name, 'identical over all common ticks' if at is None else 'first differs at tick %s' % A[at][0]))
        if at is not None and (first is None or at < first):
            first = at
    timing = next((i for i in range(n) if A[i][6:8] != B[i][6:8]), None)
    print('  (inputs, lead: wall-clock timing, not compared%s)' % ('' if timing is None else '; first differ at tick %s' % A[timing][0]))
    if first is None:
        return 0
    for i in range(max(0, first - a.context), min(n, first + a.context + 1)):
        mark = '>' if A[i][:6] != B[i][:6] else ' '
        print('%s A %s' % (mark, ' '.join(A[i])))
        print('%s B %s' % (mark, ' '.join(B[i])))
    return 1


if __name__ == '__main__':
    sys.exit(main())
