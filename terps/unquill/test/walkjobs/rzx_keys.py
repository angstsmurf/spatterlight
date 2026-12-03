#!/usr/bin/env python3
# Extract the typed lines from a Spectrum .rzx recording of a Quill game: the
# ROM's keyboard routine is replayed on the recorded port reads (8 half rows a
# frame). Prints "frame line"; also unpacks the snapshot next to the .rzx.
# Usage: python3 -I rzx_keys.py FILE.rzx
import sys,struct,zlib,collections
d=open(sys.argv[1],'rb').read(); assert d[:4]==b'RZX!'
i=10; frames=[]; info=[]
while i+5<=len(d):
    bid=d[i]; l=struct.unpack_from('<I',d,i+1)[0]; b=d[i+5:i+l]; i+=l
    if bid==0x10: info.append(('creator',b[:20].rstrip(b'\0').decode('latin1')))
    elif bid==0x30:
        fl=struct.unpack_from('<I',b)[0]; ext=b[4:8].rstrip(b'\0').decode('latin1')
        if not fl&1:
            s=b[12:]
            if fl&2: s=zlib.decompress(s)
            open(sys.argv[1]+'.snap%d.%s'%(len(info),ext.lower()),'wb').write(s); info.append(('snap',ext,len(s),len(frames)))
        else: info.append(('extsnap',ext))
    elif bid==0x80:
        n=struct.unpack_from('<I',b)[0]; fl=struct.unpack_from('<I',b,9)[0]; s=b[13:]
        if fl&2: s=zlib.decompress(s)
        j=0; prev=b''
        for _ in range(n):
            fc,ic=struct.unpack_from('<HH',s,j); j+=4
            if ic!=0xFFFF: prev=s[j:j+ic]; j+=ic
            frames.append((fc,prev))
        info.append(('input',n,fl))
print(info,file=sys.stderr)
c=collections.Counter(len(p) for _,p in frames); print('IN counts',c.most_common(12),file=sys.stderr)
nonidle=collections.Counter()
rows=[' zxcv','asdfg','qwert','12345','09876','poiuy','\nlkjh',' .mnb']
rows[0]='^zxcv'; rows[7]=' $mnb'   # ^ caps shift, $ symbol shift
sym=dict(zip('mnpozxcvbhjklrtyuiqwefgasd0987654321',
 ['.',',','"',';',':','£','?','/','*','^','-','+','=','<','>','[',']','i','<=','<>','>=','{','}','~','|','\\','_',')','(',"'",'&','%','$','#','@','!']))
out=[];line='';sets=[[None,0,0],[None,0,0]];start=0
def emit(f):
    global line,start
    out.append((start,f,line)); line=''
for f,(fc,p) in enumerate(frames):
    if len(p)<8: continue
    s=p[:8]
    keys=[rows[r][k] for r in range(8) for k in range(5) if not s[r]>>k&1]
    shift='^' in keys; ss='$' in keys
    k=[x for x in keys if x not in '^$']
    # the ROM's KEYBOARD routine: two KSTATE sets, 5 frames to free one
    for st in sets:
        if st[0] is not None:
            st[1]-=1
            if st[1]==0: st[0]=None
    if len(k)!=1: continue
    c=k[0]; m=[st for st in sets if st[0]==c]
    if m:
        st=m[0]; st[1]=5; st[2]-=1
        if st[2]: continue
        st[2]=5
    else:
        free=[st for st in sets if st[0] is None]
        if not free: continue
        free[0][:]=[c,5,35]
    ch=c
    if not line: start=f
    if ch=='\n': emit(f)
    elif shift and ch=='0': line=line[:-1]
    elif ss: line+=sym.get(ch,'?')
    else: line+=ch
if line: emit(len(frames))
for a,b,l in out: print(a,l)
