"""Find a function of one PS-X EXE in another by its machine code, ignoring addresses and immediates.
    python tools/dev/find_function.py <exe A> <address in A> <exe B> [words]
Prints the best matches in B: address, share of equal instructions (opcode, registers and function field)."""
import struct
import sys


def load(path):
    d = open(path, 'rb').read()
    base, size = struct.unpack_from('<II', d, 0x18)
    size = min(size, len(d) - 0x800)
    return base, struct.unpack_from('<%dI' % (size // 4), d, 0x800)


def mask(w):
    op = w >> 26
    if op == 0:
        return w
    if op in (2, 3):
        return op << 26
    return w & 0xFFFF0000


def main(a, addr, b, n=48):
    base, code = load(a)
    i = (int(addr, 16) - base) // 4
    pat = [mask(w) for w in code[i:i + int(n)]]
    base2, code2 = load(b)
    m2 = [mask(w) for w in code2]
    out = []
    for j in range(len(m2) - len(pat)):
        if m2[j] != pat[0] and m2[j + 1] != pat[1] and m2[j + 2] != pat[2]:
            continue
        s = sum(x == y for x, y in zip(pat, m2[j:j + len(pat)]))
        out.append((s / len(pat), base2 + j * 4))
    for s, ad in sorted(out, reverse=True)[:6]:
        print('0x%08X  %.0f%%' % (ad, s * 100))


if __name__ == '__main__':
    main(*sys.argv[1:])
