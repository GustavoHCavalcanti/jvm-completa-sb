#!/usr/bin/env python3
"""Gera Jsr.class (major 46, Java 2) com jsr/ret, como o javac antigo fazia no finally.
Equivale a:  int x = 1; try { x += 5; } finally { x += 10; } System.out.println(x);"""
import struct, sys

pool = []
def add(entry):
    pool.append(entry); return len(pool)
def utf8(s): b = s.encode(); return add(b'\x01' + struct.pack('>H', len(b)) + b)
def cls(name): return add(b'\x07' + struct.pack('>H', utf8(name)))
def nat(n, d): return add(b'\x0c' + struct.pack('>HH', utf8(n), utf8(d)))
def ref(tag, c, n, d): return add(bytes([tag]) + struct.pack('>HH', cls(c), nat(n, d)))

this = cls('Jsr'); sup = cls('java/lang/Object')
out = ref(9, 'java/lang/System', 'out', 'Ljava/io/PrintStream;')
println = ref(10, 'java/io/PrintStream', 'println', '(I)V')
code_name = utf8('Code'); main_name = utf8('main'); main_desc = utf8('([Ljava/lang/String;)V')

code = bytes([
    0x04, 0x3c,                    # 0: iconst_1; istore_1
    0x84, 0x01, 0x05,              # 2: iinc 1 5
    0xa8, 0x00, 0x0c,              # 5: jsr 17 (+12)
    0xb2]) + struct.pack('>H', out) + bytes([   # 8: getstatic System.out
    0x1b,                          # 11: iload_1
    0xb6]) + struct.pack('>H', println) + bytes([  # 12: invokevirtual println(I)
    0xb1,                          # 15: return
    0x00,                          # 16: nop
    0x4d,                          # 17: astore_2 (endereço de retorno)
    0x84, 0x01, 0x0a,              # 18: iinc 1 10
    0xa9, 0x02])                   # 21: ret 2
attr = struct.pack('>HHI', 2, 3, len(code)) + code + struct.pack('>HH', 0, 0)
method = struct.pack('>HHHH', 0x0009, main_name, main_desc, 1) + struct.pack('>HI', code_name, len(attr)) + attr

body = b''.join(pool)
data = (struct.pack('>IHHH', 0xCAFEBABE, 3, 46, len(pool) + 1) + body +
        struct.pack('>HHHH', 0x0021, this, sup, 0) + struct.pack('>H', 0) +
        struct.pack('>H', 1) + method + struct.pack('>H', 0))
open(sys.argv[1], 'wb').write(data)
