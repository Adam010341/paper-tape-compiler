"""Checks the timeline of sim/pic1_punch_job.scl: every cell must be one pulse on the right solenoid,
never both, with the take-up motor moving between two holes.
usage: check_pic1_punch_job.py <timeline.txt> [half-steps per cell used for this build]"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'host'))
from fuzz import compile_ref, crc8_ref
code = compile_ref('x=3*(4+5);print x')
fr = [0, 0, 0xA5, 0x5A, len(code), (~len(code)) & 255] + code + [crc8_ref([len(code)] + code), 0xA5, 0x5A]
want = [(b >> (7 - k)) & 1 for b in fr for k in range(8)]
per_cell = int(sys.argv[2]) if len(sys.argv) > 2 else 223

ev = [l.split(' ', 1) for l in open(sys.argv[1]).read().splitlines()]
got = []; widths = []; feeds = []; feed = 0; on = {}; overlap = 0
for t, e in ev:
    t = int(t)
    if e in ('P0 ON', 'P1 ON'):
        k = int(e[1])
        if on: overlap += 1
        on[k] = t
        if got: feeds.append(feed)
        feed = 0; got.append(k)
    elif e in ('P0 OFF', 'P1 OFF'):
        k = int(e[1]); widths.append(t - on.pop(k))
    elif e == 'F':
        feed += 1
print('holes: %d (expected %d); in the right track and order: %s' % (len(got), len(want), got == want))
print('both solenoids on at once: %d times' % overlap)
print('solenoid on-time (10 ms resolution): min %d max %d ms' % (min(widths), max(widths)))
print('motor pin changes between two holes: min %d max %d (%d half-steps, plus the coils switching off and on)' % (min(feeds), max(feeds), per_cell))
print('motor pin changes after the last hole: %d' % feed)
t0 = [int(t) for t, e in ev if e.endswith(' ON')][0]; t1 = [int(t) for t, e in ev if e.endswith('OFF')][-1]
print('punching took %.1f s for %d cells = %.2f s per cell' % ((t1 - t0) / 1000, len(want), (t1 - t0) / 1000 / len(want)))
sys.exit(0 if got == want and overlap == 0 else 1)
