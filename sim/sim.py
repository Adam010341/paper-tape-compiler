#!/usr/bin/env python3
"""Run a PIC18F4520 .elf in the MPLAB simulator with a hand-written SCL testbench body.
usage: sim.py <elf> <total_sim_ms> <body.scl> <outdir> [wall_factor]
A 10 ms TICK process is added; the log is turned into a timeline of report() lines."""
import os, re, shutil, subprocess, sys, tempfile
elf, total, body, out = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
factor = float(sys.argv[5]) if len(sys.argv) > 5 else 3.5
os.makedirs(out, exist_ok=True)
# mdb refuses file names with spaces for the stimulus and the UART file: work in a temp folder when needed
work = os.path.abspath(out)
if re.search(r'\s', work): work = tempfile.mkdtemp(prefix='tapesim')
scl = 'testbench for "pic18f4520" is\nbegin\n' + open(body).read() + '''
   clock: process is
   begin
      wait for 10 ms;
      report("TICK");
   end process clock;
end testbench;
'''
open(work + '/stim.scl', 'w').write(scl)
uart = work + '/uart_out.txt'
if os.path.exists(uart): os.remove(uart)
cmds = f'''device PIC18F4520
set oscillator.frequency 8
set oscillator.frequencyunit Mega
set uart1io.uartioenabled true
set uart1io.output file
set uart1io.outputfile {uart}
hwtool sim
program "{os.path.abspath(elf)}"
stim {work}/stim.scl
run
sleep {int(total * factor) + 6000}
halt
quit
'''
open(out + '/cmds.txt', 'w').write(cmds)
p = subprocess.run([os.path.expanduser('~/mplab_platform/bin/mdb.sh'), out + '/cmds.txt'], capture_output=True, text=True, timeout=3000)
log = p.stdout + p.stderr
open(out + '/mdb.log', 'w').write(log)
if work != os.path.abspath(out):
    for n in ('stim.scl', 'uart_out.txt'):
        if os.path.exists(work + '/' + n): shutil.copy(work + '/' + n, out + '/' + n)
    shutil.rmtree(work, ignore_errors=True)
t = 0; tl = []
for line in log.splitlines():
    line = line.strip()
    if line == 'TICK' or line.endswith('TICK'): t += 10; continue
    if re.fullmatch(r'[A-Z][A-Z0-9_ ]*( .*)?', line) and not line.startswith(('Resetting', 'Programming', 'Program ', 'Running', 'Simulator', 'Stop at')):
        tl.append((t, line))
open(out + '/timeline.txt', 'w').write('\n'.join('%d %s' % x for x in tl) + '\n')
print('sim time reached: %d ms; %d events; errors in log: %s' % (t, len(tl), [l for l in log.splitlines() if 'rror' in l][:5]))
