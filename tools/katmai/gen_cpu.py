#!/usr/bin/env python3
"""Writes cpu_ops.h, the body of the 6502 interpreter's switch, from the instruction table of
agnes (the emulator the game was tested in), so that every opcode costs the same cycles here
as there.   usage: gen_cpu.py path/to/agnes.c > cpu_ops.h
The table (opcode, name, cycles, page-cross cycle, addressing mode) is agnes's, MIT licence,
(c) 2022 Krzysztof Gabis; see README.txt."""
import re, sys

src = open(sys.argv[1], encoding='utf-8', errors='replace').read()
table = re.findall(r'INS\(0x([0-9a-f]{2}), "(\w+)", (\d), (true|false),\s+op_\w+, ADDR_MODE_(\w+)\)', src)
assert len(table) == 237, len(table)

SIZE = {'ABSOLUTE': 3, 'ABSOLUTE_X': 3, 'ABSOLUTE_Y': 3, 'ACCUMULATOR': 1, 'IMMEDIATE': 2, 'IMPLIED': 1, 'IMPLIED_BRK': 2,
        'INDIRECT': 3, 'INDIRECT_X': 2, 'INDIRECT_Y': 2, 'RELATIVE': 2, 'ZERO_PAGE': 2, 'ZERO_PAGE_X': 2, 'ZERO_PAGE_Y': 2}
ZP = ('ZERO_PAGE', 'ZERO_PAGE_X', 'ZERO_PAGE_Y')


def address(mode, pcc):
    """C that leaves the operand's address in `ad` (and in `t` the address before indexing)."""
    cross = ''
    return {
        'ABSOLUTE': 'ad = OP1 | OP2 << 8;',
        'ABSOLUTE_X': 't = OP1 | OP2 << 8; ad = (t + x) & 0xffff;' + cross,
        'ABSOLUTE_Y': 't = OP1 | OP2 << 8; ad = (t + y) & 0xffff;' + cross,
        'INDIRECT_X': 't = (OP1 + x) & 0xff; ad = nes_ram[t] | nes_ram[(t + 1) & 0xff] << 8;',
        'INDIRECT_Y': 't = OP1; t = nes_ram[t] | nes_ram[(t + 1) & 0xff] << 8; ad = (t + y) & 0xffff;' + cross,
        'ZERO_PAGE': 'ad = OP1;',
        'ZERO_PAGE_X': 'ad = (OP1 + x) & 0xff;',
        'ZERO_PAGE_Y': 'ad = (OP1 + y) & 0xff;',
    }.get(mode, '')


def get(mode):
    return 'OP1' if mode == 'IMMEDIATE' else 'nes_ram[ad]' if mode in ZP else 'RD(ad)'


def put(mode, v):
    return 'nes_ram[ad] = %s;' % v if mode in ZP else 'WR(ad, %s);' % v


SHIFT = {  # value in v: the carry out and the new value
    'ASL': 'fc = v >> 7; v = (v << 1) & 0xff;', 'LSR': 'fc = v & 1; v >>= 1;',
    'ROL': 't = fc; fc = v >> 7; v = ((v << 1) | t) & 0xff;', 'ROR': 't = fc; fc = v & 1; v = (v >> 1) | (t << 7);'}
ADC = 't = a + v + fc; fv = ~(a ^ v) & (a ^ t) & 0x80; fc = t >> 8; a = t & 0xff; nz = a;'
SBC = 't = a + (v ^ 0xff) + fc; fv = (a ^ v) & (a ^ t) & 0x80; fc = (t >> 8) & 1; a = t & 0xff; nz = a;'
LOGIC = {'ORA': '|', 'AND': '&', 'EOR': '^'}
BRANCH = {'BCC': '!fc', 'BCS': 'fc', 'BEQ': '!(nz & 0xff)', 'BNE': '(nz & 0xff)', 'BMI': '(nz & 0x180)', 'BPL': '!(nz & 0x180)',
          'BVC': '!fv', 'BVS': 'fv'}
FLAG = {'CLC': 'fc = 0;', 'SEC': 'fc = 1;', 'CLD': 'fd = 0;', 'SED': 'fd = 1;', 'CLI': 'fi = 0;', 'SEI': 'fi = 1;', 'CLV': 'fv = 0;'}
MOVE = {'TAX': 'x = a; nz = x;', 'TAY': 'y = a; nz = y;', 'TSX': 'x = sp; nz = x;', 'TXA': 'a = x; nz = a;', 'TXS': 'sp = x;',
        'TYA': 'a = y; nz = a;', 'INX': 'x = (x + 1) & 0xff; nz = x;', 'INY': 'y = (y + 1) & 0xff; nz = y;',
        'DEX': 'x = (x - 1) & 0xff; nz = x;', 'DEY': 'y = (y - 1) & 0xff; nz = y;'}
COMBO = {'SLO': ('ASL', 'a |= %s; nz = a;'), 'RLA': ('ROL', 'a &= %s; nz = a;'), 'SRE': ('LSR', 'a ^= %s; nz = a;'),
         'RRA': ('ROR', 'v = %s; ' + ADC)}


def body(name, mode):
    g, size = get(mode), SIZE[mode]
    nxt = 'pc += %d;' % size
    if name in BRANCH:
        return ('if (%s) { t = OP1; ad = (pc + 2 + (t ^ 0x80) - 0x80) & 0xffff; t = ((pc + 2) ^ ad) & 0xff00 ? 12 : 9; '
                'IDLE(ad, t); pc = ad; ticks += t; } else { pc += 2; ticks += 6; }' % BRANCH[name])
    if name in FLAG:
        return FLAG[name] + ' ' + nxt
    if name in MOVE:
        return MOVE[name] + ' ' + nxt
    if name == 'NOP':
        return nxt
    if name in LOGIC:
        return 'a %s= %s; nz = a; %s' % (LOGIC[name], g, nxt)
    if name == 'LDA': return 'a = %s; nz = a; %s' % (g, nxt)
    if name == 'LDX': return 'x = %s; nz = x; %s' % (g, nxt)
    if name == 'LDY': return 'y = %s; nz = y; %s' % (g, nxt)
    if name == 'LAX': return 'a = x = %s; nz = a; %s' % (g, nxt)
    if name == 'STA': return put(mode, 'a') + ' ' + nxt
    if name == 'STX': return put(mode, 'x') + ' ' + nxt
    if name == 'STY': return put(mode, 'y') + ' ' + nxt
    if name == 'SAX': return put(mode, 'a & x') + ' ' + nxt
    if name == 'ADC': return 'v = %s; %s %s' % (g, ADC, nxt)
    if name == 'SBC': return 'v = %s; %s %s' % (g, SBC, nxt)
    if name in ('CMP', 'CPX', 'CPY'):
        r = {'CMP': 'a', 'CPX': 'x', 'CPY': 'y'}[name]
        return 'v = %s; fc = %s >= v; nz = (%s - v) & 0xff; %s' % (g, r, r, nxt)
    if name == 'BIT': return 'v = %s; fv = v & 0x40; nz = (a & v) | ((v & 0x80) << 1); %s' % (g, nxt)
    if name in SHIFT:
        if mode == 'ACCUMULATOR':
            return 'v = a; %s a = v; nz = a; %s' % (SHIFT[name], nxt)
        return 'v = %s; %s %s nz = v; %s' % (g, SHIFT[name], put(mode, 'v'), nxt)
    if name in ('INC', 'DEC'):
        return 'v = (%s %s 1) & 0xff; %s nz = v; %s' % (g, '+' if name == 'INC' else '-', put(mode, 'v'), nxt)
    if name in COMBO:                       # the shift, stored; then the second half reads the byte again, as agnes does
        sh, rest = COMBO[name]
        return 'v = %s; %s %s nz = v; %s %s' % (g, SHIFT[sh], put(mode, 'v'), rest % g, nxt)
    if name == 'DCP': return 'v = (%s - 1) & 0xff; %s v = %s; fc = a >= v; nz = (a - v) & 0xff; %s' % (g, put(mode, 'v'), g, nxt)
    if name == 'ISC': return 'v = (%s + 1) & 0xff; %s v = %s; %s %s' % (g, put(mode, 'v'), g, SBC, nxt)
    if name == 'ANC': return 'a &= %s; nz = a; fc = a >> 7; %s' % (g, nxt)
    if name == 'ALR': return 'a &= %s; fc = a & 1; a >>= 1; nz = a; %s' % (g, nxt)
    if name == 'ARR': return 'a &= %s; a = (a >> 1) | (fc << 7); nz = a; fc = (a >> 6) & 1; fv = ((a >> 6) ^ (a >> 5)) & 1; %s' % (g, nxt)
    if name == 'AXS': return 'v = %s; t = a & x; fc = t >= v; x = (t - v) & 0xff; nz = x; %s' % (g, nxt)
    if name == 'PHA': return 'PUSH(a); ' + nxt
    if name == 'PHP': return 'PUSH(FLAGS() | 0x30); ' + nxt
    if name == 'PLA': return 'a = POP(); nz = a; ' + nxt
    if name == 'PLP': return 't = POP(); SETFLAGS(t); ' + nxt
    if name == 'JMP':
        if mode == 'INDIRECT':
            return 't = OP1 | OP2 << 8; pc = RD(t) | RD((t & 0xff00) | ((t + 1) & 0xff)) << 8;'
        return 'pc = ad;'
    if name == 'JSR': return 't = pc + 2; PUSH(t >> 8); PUSH(t & 0xff); pc = ad;'
    if name == 'RTS': return 't = POP(); t |= POP() << 8; pc = (t + 1) & 0xffff;'
    if name == 'RTI': return 't = POP(); SETFLAGS(t); t = POP(); t |= POP() << 8; pc = t;'
    if name == 'BRK':
        return 't = (pc + 2) & 0xffff; PUSH(t >> 8); PUSH(t & 0xff); PUSH(FLAGS() | 0x30); pc = RD(0xfffe) | RD(0xffff) << 8; fi = 1;'
    raise SystemExit('no code for ' + name)


out = ['/* Written by gen_cpu.py from the instruction table of agnes. Do not edit. */']
for opc, name, cycles, pcc, mode in table:
    a = address(mode, pcc == 'true')
    c = int(cycles) * 3
    if name in BRANCH: tk = ''
    elif pcc == 'true' and mode in ('ABSOLUTE_X', 'ABSOLUTE_Y', 'INDIRECT_Y'): tk = ' ticks += (t ^ ad) & 0xff00 ? %d : %d;' % (c + 3, c)
    else: tk = ' ticks += %d;' % c
    b = body(name, mode)
    if name in ('ISC', 'DCP', 'SLO', 'RLA', 'SRE', 'RRA') or (name in SHIFT and mode != 'ACCUMULATOR') or name in ('INC', 'DEC'):
        assert pcc == 'false', (opc, name)      # these use t for something else
    if 't = fc;' in b or 't = a +' in b or 't = a &' in b:
        assert 'ticks += (t ^' not in tk or name in ('ADC', 'SBC'), (opc, name)
    if tk.startswith(' ticks += (t ^'):          # the crossing is worked out before the instruction changes t
        a += ' cyc = (t ^ ad) & 0xff00 ? %d : %d;' % (c + 3, c)
        tk = ' ticks += cyc;'
    out.append('case 0x%s: /* %s %s */ %s%s%s break;' % (opc, name, mode.lower(), a + ' ' if a else '', b, tk))
sys.stdout.write('\n'.join(out) + '\n')
