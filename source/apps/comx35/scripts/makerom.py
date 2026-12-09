#!/usr/bin/env python3
# *******************************************************************************************
#
#       Name :      makerom.py
#       Purpose :   Make app/rom.c from the ROM image (documents/comx.rom)
#       Date :      9th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk)
#
# *******************************************************************************************

import sys

source = sys.argv[1] if len(sys.argv) > 1 else "../../../documents/comx.rom"
target = sys.argv[2] if len(sys.argv) > 2 else "app/rom.c"
data = open(source, "rb").read()
assert len(data) == 0x4000, "The ROM should be 16K"
with open(target, "w") as f:
    f.write("//\n//      COMX-35 ROM, made from comx.rom by scripts/makerom.py : do not edit.\n//\n\n")
    f.write('#include "comx35.h"\n\n')
    f.write("const uint8_t comxROM[ROM_SIZE] = {\n")
    for i in range(0, len(data), 16):
        f.write("    " + ",".join("0x%02x" % b for b in data[i:i+16]) + ",\n")
    f.write("};\n")
