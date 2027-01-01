"""Lists the pixel setups D3D makes up at run time, from RECOMP_SHADER_NOTES files.

Run in the project folder: python tools/shader-list.py notes1.txt notes2.txt ..."""
import sys
seen={}
for f in sys.argv[1:]:
    for l in open(f):
        t=l.split()
        if t[0]!='P': continue
        k=[int(v,16) for v in t[4:]]
        if k[45]&0xFFFF or k[45]!=0x210000: continue   # a definition from the program
        k[41]=0; k[43]=0
        seen.setdefault(tuple(k),1)
o=['/* Written by tools/shader-list.py from RECOMP_SHADER_NOTES files.',' *',' * The register settings D3D itself makes up for the fixed texture stages ("texture times',' * colour" and the like). They are numbers for the graphics chip, not data from the disc;'," * everything that is on the disc is found in the player's own copy. */",'static const uint32_t k_pixel[][46] = {']
for k in seen: o.append('    { '+', '.join('0x%X'%v if v>9 else str(v) for v in k)+' },')
o.append('};')
open('src/shader_list.h','w',newline='\n').write('\n'.join(o)+'\n'); print(len(seen),'setups')
