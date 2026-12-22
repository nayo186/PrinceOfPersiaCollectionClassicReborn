"""Lists or extracts the files of the FM Towns CD's data track (ISO 9660 in
the raw 2352-byte sectors of a .img / .bin image), and lists its tracks.

    python tools/fmtownsCd.py <image.img>                 list the files
    python tools/fmtownsCd.py <image.img> <out folder>    extract them
    python tools/fmtownsCd.py <image.cue> tracks          list the tracks

The image is only read.
"""
import os
import re
import struct
import sys

SECTOR = 2352       # a raw sector: 16 bytes of header, 2048 of data, the rest checks
DATA = 16


def sector(img, n):
    img.seek(n * SECTOR + DATA)
    return img.read(2048)


def read(img, lba, size):
    data = b''.join(sector(img, lba + k) for k in range((size + 2047) // 2048))
    return data[:size]


def files(img):
    """(path, first sector, size) of every file, in the directory's order"""
    pvd = sector(img, 16)
    if pvd[1:6] != b'CD001':
        sys.exit('no ISO 9660 volume in the first track')
    out = []

    def walk(lba, size, path):
        data = read(img, lba, size)
        i = 0
        while i < len(data):
            n = data[i]
            if n == 0:   # the rest of this sector is empty
                i = (i // 2048 + 1) * 2048
                continue
            rec = data[i:i + n]
            i += n
            name = rec[33:33 + rec[32]]
            if name in (b'\x00', b'\x01'):
                continue
            name = name.decode('ascii', 'replace').split(';')[0]
            elba = struct.unpack('<I', rec[2:6])[0]
            esize = struct.unpack('<I', rec[10:14])[0]
            if rec[25] & 2:
                walk(elba, esize, path + name + '/')
            else:
                out.append((path + name, elba, esize))

    root = pvd[156:190]
    walk(struct.unpack('<I', root[2:6])[0], struct.unpack('<I', root[10:14])[0], '')
    return out


def tracks(cue):
    """The tracks of a .cue: number, kind, first sector"""
    out = []
    track = None
    for line in open(cue, encoding='latin-1'):
        m = re.match(r'\s*TRACK (\d+) (\S+)', line)
        if m:
            track = (int(m.group(1)), m.group(2))
        m = re.match(r'\s*INDEX 01 (\d+):(\d+):(\d+)', line) or re.match(r'\s*INDEX 1 (\d+):(\d+):(\d+)', line)
        if m and track:
            mm, ss, ff = map(int, m.groups())
            out.append((track[0], track[1], (mm * 60 + ss) * 75 + ff))
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    if len(sys.argv) > 2 and sys.argv[2] == 'tracks':
        found = tracks(sys.argv[1])
        image = os.path.join(os.path.dirname(sys.argv[1]),
                             re.search(r'FILE "([^"]+)"', open(sys.argv[1], encoding='latin-1').read()).group(1))
        end = os.path.getsize(image) // SECTOR
        for k, (n, kind, start) in enumerate(found):
            stop = found[k + 1][2] if k + 1 < len(found) else end
            print('%2d %-10s sector %6d  %6.1f s' % (n, kind, start, (stop - start) / 75))
        return
    with open(sys.argv[1], 'rb') as img:
        listing = files(img)
        if len(sys.argv) == 2:
            for path, lba, size in listing:
                print('%10d  %-14s sector %d' % (size, path, lba))
            return
        out = sys.argv[2]
        for path, lba, size in listing:
            target = os.path.join(out, path)
            os.makedirs(os.path.dirname(target) or out, exist_ok=True)
            with open(target, 'wb') as f:
                f.write(read(img, lba, size))
        print(len(listing), 'files in', out)


if __name__ == '__main__':
    main()
