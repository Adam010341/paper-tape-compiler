#!/usr/bin/env python3
"""Compare the C compiler/VM (./tapec --fuzz) with an independent Python version.

The Python version below is a line-by-line port of the JavaScript that runs in
the project web page (regular-expression tokenizer, lists for stacks), so the
two implementations share the specification but no code.
Usage: python3 fuzz.py [number of cases] [seed]
"""
import random, re, subprocess, sys

PUSH, LOAD, STORE, ADD, SUB, MUL, DIV, PRINT, HALT = 1, 2, 3, 0x10, 0x11, 0x12, 0x13, 0x20, 0xFF
PREC = {'+': 1, '-': 1, '*': 2, '/': 2}
OPC = {'+': ADD, '-': SUB, '*': MUL, '/': DIV}

class Err(Exception):
    pass

def compile_ref(src):
    code = []
    def expr(s):
        ops, want = [], True
        for t in re.findall(r'[0-9]+|[a-z]|[-+*/()]|\S', s):
            if re.fullmatch(r'[0-9]+', t):
                if not want: raise Err('NEED_OP')
                if int(t) > 255: raise Err('RANGE')
                code.extend([PUSH, int(t)]); want = False
            elif re.fullmatch(r'[a-z]', t):
                if not want: raise Err('NEED_OP')
                code.extend([LOAD, ord(t) - 97]); want = False
            elif t in PREC:
                if want: raise Err('NEED_VALUE')
                while ops and ops[-1] != '(' and PREC[ops[-1]] >= PREC[t]:
                    code.append(OPC[ops.pop()])
                ops.append(t); want = True
            elif t == '(':
                if not want: raise Err('NEED_OP')
                ops.append(t)
            elif t == ')':
                if want: raise Err('NEED_VALUE')
                while ops and ops[-1] != '(':
                    code.append(OPC[ops.pop()])
                if not ops: raise Err('PAREN')
                ops.pop()
            else:
                raise Err('CHAR')
        if want: raise Err('INCOMPLETE')
        while ops:
            o = ops.pop()
            if o == '(': raise Err('PAREN')
            code.append(OPC[o])
    stmts = [s.strip(' \t') for s in src.lower().split(';')]
    stmts = [s for s in stmts if s]
    if not stmts: raise Err('EMPTY')
    for st in stmts:
        m = re.fullmatch(r'print[ \t]+([a-z])', st)
        if m:
            code.extend([LOAD, ord(m.group(1)) - 97, PRINT]); continue
        m = re.fullmatch(r'([a-z])[ \t]*=(.*)', st)
        if not m: raise Err('STATEMENT')
        expr(m.group(2)); code.extend([STORE, ord(m.group(1)) - 97])
    code.append(HALT)
    if len(code) > 255: raise Err('TOO_LONG')
    dep = mx = 0; i = 0
    while i < len(code):
        o = code[i]
        if o in (PUSH, LOAD): dep += 1; i += 1
        elif o == STORE: dep -= 1; i += 1
        elif o != HALT: dep -= 1
        mx = max(mx, dep); i += 1
    if mx > 8: raise Err('DEPTH')
    return code

def run_ref(code):
    st, v, out, pc = [], [0] * 26, [], 0
    while pc < len(code):
        o = code[pc]; pc += 1
        if o in (PUSH, LOAD):
            if len(st) >= 8: out.append('ERR STACK'); break
            a = code[pc]; pc += 1
            st.append(a if o == PUSH else v[a % 26])
        elif o == HALT: break
        elif o in (STORE, PRINT):
            if not st: out.append('ERR STACK'); break
            a = st.pop()
            if o == STORE: v[code[pc] % 26] = a; pc += 1
            else: out.append(str(a))
        elif ADD <= o <= DIV:
            if len(st) < 2: out.append('ERR STACK'); break
            b = st.pop(); a = st.pop()
            if o == ADD: st.append((a + b) & 0xFFFF)
            elif o == SUB: st.append((a - b) & 0xFFFF)
            elif o == MUL: st.append((a * b) & 0xFFFF)
            else:
                if not b: out.append('DIV BY 0'); break
                st.append(a // b)
        else: out.append('ERR OPCODE'); break
    return out

def crc8_ref(data):
    c = 0xFF
    for b in data:
        c ^= b
        for _ in range(8):
            c = ((c << 1) ^ 0x07) & 0xFF if c & 0x80 else (c << 1) & 0xFF
    return c

# ---------- random programs ----------
def gen_expr(r, depth):
    k = r.random()
    if depth <= 0 or k < 0.30: return str(r.choice([0, 1, 2, 3, 7, 9, 10, 42, 100, 200, 255, r.randint(0, 255)]))
    if k < 0.45: return r.choice('abcxyz')
    if k < 0.60: return '(' + gen_expr(r, depth - 1) + ')'
    sp = r.choice(['', '', ' '])
    return gen_expr(r, depth - 1) + sp + r.choice('+-*/') + sp + gen_expr(r, depth - 1)

def gen_valid(r):
    parts = []
    for _ in range(r.randint(1, 5)):
        if r.random() < 0.3: parts.append('print ' + r.choice('abcxyz'))
        else: parts.append(r.choice('abcxyz') + r.choice(['=', ' = ', '= ']) + gen_expr(r, r.randint(0, 5)))
    return r.choice([';', '; ', ' ;']).join(parts)

ALPHA = 'abcxyzp0123456789+-*/()=; \tprint$A#.'
def mutate(r, s):
    s = list(s)
    for _ in range(r.randint(1, 3)):
        k = r.random(); i = r.randint(0, len(s)) if s else 0
        if k < 0.35 and s: del s[min(i, len(s) - 1)]
        elif k < 0.7: s.insert(i, r.choice(ALPHA))
        elif s: s[min(i, len(s) - 1)] = r.choice(ALPHA)
    return ''.join(s)

def gen(r):
    k = r.random()
    if k < 0.03:                       # deep right-nested sums: needs 2 + depth stack slots
        d = r.randint(4, 10)
        return 'a=' + '1+(' * d + '2+3' + ')' * d + ';print a'
    if k < 0.40: return gen_valid(r)
    if k < 0.85: return mutate(r, gen_valid(r))
    if k < 0.90: return ';'.join(r.choice(['a=1', 'b=a+2', 'print a', 'c=(a)*3']) for _ in range(r.randint(40, 90)))
    return ''.join(r.choice(ALPHA) for _ in range(r.randint(0, 30)))

def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 200000
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    r = random.Random(seed)
    assert crc8_ref([0]) == 0xF3, hex(crc8_ref([0]))      # the constant test_core.c checks
    cases = [gen(r) for _ in range(n)]
    got = subprocess.run(['./tapec', '--fuzz'], input='\n'.join(cases) + '\n', capture_output=True, text=True, check=True).stdout.split('\n')
    if len(got) - 1 != n:
        print('tapec answered %d lines for %d cases' % (len(got) - 1, n)); return 1
    bad = ok = err = 0; kinds = {}
    for src, line in zip(cases, got):
        try:
            code = compile_ref(src)
            want = 'OK' + ''.join(' %02X' % b for b in code) + ' |' + ''.join(' ' + x for x in run_ref(code)[:8])
            ok += 1
        except Err as e:
            want = 'ERR ' + str(e); err += 1; kinds[str(e)] = kinds.get(str(e), 0) + 1
        if want != line:
            bad += 1
            if bad <= 10: print('MISMATCH %r\n   python: %s\n   C:      %s' % (src, want, line))
    print('%d cases (%d compile, %d rejected), %d mismatches' % (n, ok, err, bad))
    print('rejected by kind:', ' '.join('%s=%d' % kv for kv in sorted(kinds.items())))
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main())
