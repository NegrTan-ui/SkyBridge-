#!/bin/sh
set -e
F="--target=arm-none-eabi -mcpu=arm7tdmi"
clang $F -c crt0.s -o crt0.o
clang $F -mthumb -O2 -ffreestanding -fno-builtin -Wall -c main.c -o main.o
ld.lld -T gba.ld crt0.o main.o -o game.elf
llvm-objcopy -O binary game.elf skybridge.gba
python3 - <<'PY'
p='skybridge.gba'; d=bytearray(open(p,'rb').read())
d[0xBD]=(-sum(d[0xA0:0xBD])-0x19)&255
open(p,'wb').write(d)
PY
