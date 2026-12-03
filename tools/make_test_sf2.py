#!/usr/bin/env python3
"""Crea una piccola SoundFont 2 di prova (due preset sintetici, nessun campione di terzi):
banco 0 programma 0 "PROVA SENO" (seno con un po' di seconda armonica) e programma 32 "PROVA BASSO" (dente di sega morbido).
Uso: python3 make_test_sf2.py prova.sf2"""
import math
import struct
import sys

SR = 44100
ROOT = 60
LEN = SR  # 1 s di campione, loop sull'ultimo mezzo secondo


def wave(kind):
    f = 440.0 * 2 ** ((ROOT - 69) / 12)
    period = SR / f
    n_cycles = int(LEN / period)
    n = int(round(n_cycles * period))          # loop su periodi interi
    out = []
    for i in range(n):
        ph = 2 * math.pi * f * i / SR
        if kind == 0:
            v = math.sin(ph) + 0.25 * math.sin(2 * ph)
        else:
            v = sum(math.sin(k * ph) / k * math.exp(-k / 6) for k in range(1, 16))
        out.append(v)
    peak = max(abs(v) for v in out)
    return [int(v / peak * 26000) for v in out], n


def chunk(tag, data):
    pad = b"\0" if len(data) % 2 else b""
    return tag + struct.pack("<I", len(data)) + data + pad


def lst(tag, body):
    return chunk(b"LIST", tag + body)


def name20(s):
    return s.encode("ascii")[:19].ljust(20, b"\0")


samples, starts = [], []
data = b""
pos = 0
for kind in (0, 1):
    s, n = wave(kind)
    starts.append((pos, pos + n, pos + n // 2, pos + n))
    data += struct.pack("<%dh" % n, *s) + b"\0\0" * 46  # 46 zeri dopo ogni campione, come vuole lo standard
    pos += n + 46

info = lst(b"INFO", chunk(b"ifil", struct.pack("<HH", 2, 1)) + chunk(b"isng", b"EMU8000\0") + chunk(b"INAM", b"Tubi di Chiesa prova\0"))
sdta = lst(b"sdta", chunk(b"smpl", data))

GEN_KEYRANGE, GEN_ATTACK, GEN_RELEASE, GEN_SAMPLEMODES, GEN_SAMPLEID, GEN_INSTRUMENT, GEN_ROOT = 43, 34, 38, 54, 53, 41, 58
names = ["PROVA SENO", "PROVA BASSO"]
programs = [0, 32]

phdr = b"".join(name20(names[i]) + struct.pack("<HHHIII", programs[i], 0, i, 0, 0, 0) for i in range(2))
phdr += name20("EOP") + struct.pack("<HHHIII", 0, 0, 2, 0, 0, 0)
pbag = b"".join(struct.pack("<HH", i, 0) for i in range(2)) + struct.pack("<HH", 2, 0)
pmod = struct.pack("<HHhHH", 0, 0, 0, 0, 0)
pgen = b"".join(struct.pack("<HH", GEN_INSTRUMENT, i) for i in range(2)) + struct.pack("<HH", 0, 0)
inst = name20("SENO") + struct.pack("<H", 0) + name20("BASSO") + struct.pack("<H", 1) + name20("EOI") + struct.pack("<H", 2)
ibag = b"".join(struct.pack("<HH", i * 5, 0) for i in range(2)) + struct.pack("<HH", 10, 0)
imod = struct.pack("<HHhHH", 0, 0, 0, 0, 0)


def gen(op, amount, signed=False):
    return struct.pack("<Hh" if signed else "<HH", op, amount)


igen = b""
for i in range(2):
    igen += struct.pack("<HBB", GEN_KEYRANGE, 0, 127)
    igen += gen(GEN_ATTACK, -7972 if i == 0 else -9000, True)      # ~10 ms / ~5 ms
    igen += gen(GEN_RELEASE, -1200, True)                          # 0,5 s
    igen += gen(GEN_SAMPLEMODES, 1)                                # loop continuo
    igen += gen(GEN_SAMPLEID, i)
igen += struct.pack("<HH", 0, 0)
shdr = b""
for i in range(2):
    a, b, ls, le = starts[i]
    shdr += name20(["SENO", "BASSO"][i]) + struct.pack("<IIIIIBbHH", a, b, ls, le, SR, ROOT, 0, 0, 1)
shdr += name20("EOS") + struct.pack("<IIIIIBbHH", 0, 0, 0, 0, 0, 0, 0, 0, 0)
pdta = lst(b"pdta", chunk(b"phdr", phdr) + chunk(b"pbag", pbag) + chunk(b"pmod", pmod) + chunk(b"pgen", pgen)
           + chunk(b"inst", inst) + chunk(b"ibag", ibag) + chunk(b"imod", imod) + chunk(b"igen", igen) + chunk(b"shdr", shdr))
body = b"sfbk" + info + sdta + pdta
out = sys.argv[1] if len(sys.argv) > 1 else "prova.sf2"
with open(out, "wb") as f:
    f.write(b"RIFF" + struct.pack("<I", len(body)) + body)
print("scritto", out)
