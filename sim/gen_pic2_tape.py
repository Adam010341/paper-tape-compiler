#!/usr/bin/env python3
"""Writes sim/pic2_read_tape.scl: analog stimulus for PIC #2 in the MPLAB simulator.
Paper = 3800 mV, hole = 300 mV on AN0 (track 0) / AN1 (track 1). Cells pass faster than on the
real machine (80 ms each) so that the run stays short; the decoder does not care about speed."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'host'))
from fuzz import compile_ref, crc8_ref

def frame(src):
    code = compile_ref(src)
    return [0, 0, 0xA5, 0x5A, len(code), (~len(code)) & 255] + code + [crc8_ref([len(code)] + code), 0xA5, 0x5A]
def cells(fr): return [(b >> (7 - k)) & 1 for b in fr for k in range(8)]

L = []
def w(s): L.append('      ' + s)
def play(cs):
    for c in cs:
        w('AN%d <= 300 mV;' % c); w('wait for 40 ms;'); w('AN%d <= 3800 mV;' % c); w('wait for 40 ms;')

L.append('   tape: process is'); w('variable s : string;'); L.append('   begin')
w("RB2 <= '1';"); w('AN0 <= 3800 mV;'); w('AN1 <= 3800 mV;'); w('wait for 2400 ms;')
w('report("GLITCH 2 MS");'); w('AN0 <= 300 mV;'); w('wait for 2 ms;'); w('AN0 <= 3800 mV;'); w('wait for 60 ms;')
good = cells(frame('x=3*(4+5);print x'))
w('report("TAPE 1 GOOD");'); play(good); w('wait for 600 ms;')
bad = list(good); bad[100] ^= 1
w('report("TAPE 2 ONE HOLE IN THE WRONG TRACK");'); play(bad); w('wait for 600 ms;')
w('report("TAPE 3 STOPS AFTER 60 CELLS");'); play(good[:60]); w('wait for 3600 ms;')
w('report("VIRTUAL TAPE OVER UART");')
txt = ''.join(':%02X\r' % b for b in frame('y=6*7;print y'))
w('s := "%s";' % ' '.join('%02X' % ord(ch) for ch in txt)); w('packetin(s, RCREG, true);')
w('wait;'); L.append('   end process tape;')
for n in (3, 4, 5):
    L += ['   l%d: process is' % n, '   begin', '      wait on RB%d;' % n, "      if RB%d == '1' then" % n,
          '         report("RB%d ON");' % n, '      else', '         report("RB%d OFF");' % n, '      end if;', '   end process l%d;' % n]
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pic2_read_tape.scl'), 'w').write('\n'.join(L) + '\n')
print('cells per tape:', len(good), ' stimulus lines:', len(L), ' sim time about %.1f s' % (2.4 + 0.08 * (2 * len(good) + 60) + 4.8 + 1.5))
