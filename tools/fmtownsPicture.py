"""Exports the FM Towns version's pictures to PNG: the screens and scenes
drawn by SUBPROG.COM's function 0xC (2810:24a9), 8 colours in 3 planes,
640 pixels a row (see docs/POP1_FMTOWNS.md, "Las imagenes").

    python tools/fmtownsPicture.py <PALET.DAT> <out folder> <picture>...

The pictures come from PRI1.DAT (tools/fmtownsDisk.py) or the CD
(tools/fmtownsCd.py). A file of another kind is skipped with a message.
"""
import os
import struct
import sys
from PIL import Image

def palette(path):
    d=open(path,'rb').read()
    cols=[(0,0,0)]
    for k in range(7):
        w=struct.unpack_from('<H',d,2*k)[0]
        g,r,b=(w>>8)&15,(w>>4)&15,w&15
        cols.append((r*17,g*17,b*17))
    return cols
def decode(data, start=0):
    w,h=struct.unpack_from('<HH',data,0)
    planes=[bytearray(32000) for _ in range(3)]
    si=4; di=start; warn=set()
    def emit(vals,count):
        nonlocal di
        for _ in range(count):
            for p in range(3): planes[p][di%32000]=vals[p]
            di+=1
    for row in range(h):
        rowstart=di; left=w
        while left>0:
            c=data[si]; si+=1; count=1
            if c&15==0:
                n=c>>4
                if n==0: n=data[si]; si+=1
                count=n+1; c=data[si]; si+=1
            t=c&15; n=c>>4
            if t==1:
                b=data[si]; si+=1; emit((b,b,b),count); used=count
            elif t==2:
                a,b=data[si],data[si+1]; si+=2
                v={0:(a,a,b),1:(a,b,a),2:(a,b,b)}.get(n)
                if v is None: warn.add(('t2',n)); v=(a,a,b)
                emit(v,count); used=count
            elif t==3:
                v=(data[si],data[si+1],data[si+2]); si+=3; emit(v,count); used=count
            elif t in (4,5):
                k=0 if t==4 else 255
                pat={0:'CCR',1:'CRC',2:'RCC',3:'CRR',4:'RCR',5:'RRC'}.get(n)
                if pat is None: warn.add(('t45',n)); pat='CCR'
                if n==0: warn.add('t45-0')
                v=[]
                for ch in pat:
                    if ch=='C': v.append(k)
                    else: v.append(data[si]); si+=1
                emit(tuple(v),count); used=count
            elif t==6:
                v=tuple(255 if (n>>p)&1 else 0 for p in range(3)); emit(v,count); used=count
            elif t==7:
                back=(n+1)*80; cnt=data[si]; si+=1
                src=di-back
                for _ in range(cnt):
                    for p in range(3): planes[p][di%32000]=planes[p][src%32000]
                    di+=1; src+=1
                used=cnt
            else:
                raise ValueError('command %d at row %d, byte %d'%(t,row,si-1))
            left-=used
        if left!=0: warn.add(('row', row, left))
        di=rowstart+80
    return w,h,planes,warn,si
def image(planes,h,cols):
    img=Image.new('RGB',(640,h)); px=img.load()
    for y in range(h):
        for xb in range(80):
            for bit in range(8):
                m=0x80>>bit
                c=sum(1<<p for p in range(3) if planes[p][y*80+xb]&m)
                px[xb*8+bit,y]=cols[c]
    return img

def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    cols = palette(sys.argv[1])
    os.makedirs(sys.argv[2], exist_ok=True)
    for path in sys.argv[3:]:
        data = open(path, 'rb').read()
        w, h = struct.unpack_from('<HH', data, 0)
        try:
            w, h, planes, warn, used = decode(data)
        except (ValueError, IndexError) as e:
            print(path, 'is not a picture:', e)
            continue
        if used != len(data) or warn:
            print(path, 'is not a picture: %d of %d bytes used' % (used, len(data)), warn or '')
            continue
        name = os.path.splitext(os.path.basename(path))[0] + '.png'
        image(planes, h, cols).crop((0, 0, w * 8, h)).save(os.path.join(sys.argv[2], name))
        print(name, '%dx%d' % (w * 8, h))


if __name__ == '__main__':
    main()
