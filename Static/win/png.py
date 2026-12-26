"""png.py <picture.ppm> <picture.png>: for looking at the test pictures; Windows has no sips."""
import struct, sys, zlib
kind, size, _, pixels = open(sys.argv[1], 'rb').read().split(b'\n', 3)
w, h = map(int, size.split())
def chunk(name, data):
    return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))
rows = b''.join(b'\0' + pixels[y * w * 3:(y + 1) * w * 3] for y in range(h))
open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
                              + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))
