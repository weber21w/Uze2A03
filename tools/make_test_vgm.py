#!/usr/bin/env python3
"""Create a small looping NES APU pulse diagnostic for the bundled UZE."""
from pathlib import Path
import struct
root=Path(__file__).resolve().parents[1]
header=bytearray(256);header[:4]=b'Vgm '
for offset,value in [(8,0x161),(0x18,44100),(0x20,44100),(0x24,60),(0x34,0xcc),(0x84,1789773)]:
    struct.pack_into('<I',header,offset,value)
commands=bytes([0xb4,0x15,1,0xb4,0,0xbf,0xb4,2,0xfd,0xb4,3,8])
loop=256+len(commands);commands+=bytes([0x61,0x44,0xac,0x66])
fields=['Uze2A03 Shared Player NES Pulse Diagnostic','','Uzebox Diagnostics','','Nintendo NES','','Lee Weber','','2026','Uze2A03','']
text=('\0'.join(fields)+'\0').encode('utf-16le')
gd3=b'Gd3 '+struct.pack('<II',0x100,len(text))+text
struct.pack_into('<I',header,0x14,256+len(commands)-0x14)
struct.pack_into('<I',header,0x1c,loop-0x1c)
output=header+commands+gd3;struct.pack_into('<I',output,4,len(output)-4)
(root/'vgm').mkdir(exist_ok=True);(root/'vgm/NESTEST.VGM').write_bytes(output)
print('Generated vgm/NESTEST.VGM:',len(output),'bytes')
