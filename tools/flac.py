"""Minimal pure-Python FLAC frame decoder (standard library only).

Decodes a run of headerless FLAC frames, as stored in CHD 'cdfl' hunks: 2 channels,
16-bit samples, any block size. Returns the samples and the number of bytes consumed,
so the caller can find the data that follows the last frame.

Speed trick: the input is turned into a '0'/'1' string once, so unary codes are found
with str.find and fixed-width fields with int(slice, 2), both in C.
"""
from operator import mul

_BLOCK_SIZES = {1: 192, 2: 576, 3: 1152, 4: 2304, 5: 4608}
_SAMPLE_SIZES = {0: 16, 1: 8, 2: 12, 4: 16, 5: 20, 6: 24}


class FlacError(Exception):
    pass


class _Bits:
    __slots__ = ("s", "pos")

    def __init__(self, data):
        self.s = bin(int.from_bytes(data, "big"))[2:].zfill(8 * len(data)) if data else ""
        self.pos = 0

    def read(self, n):
        if n == 0:
            return 0
        p = self.pos
        self.pos = p + n
        v = self.s[p:p + n]
        if len(v) != n:
            raise FlacError("read past end of data")
        return int(v, 2)

    def sread(self, n):
        v = self.read(n)
        return v - (1 << n) if n and v >> (n - 1) else v

    def unary(self):
        q = self.s.find("1", self.pos)
        if q < 0:
            raise FlacError("unary code runs past end of data")
        n = q - self.pos
        self.pos = q + 1
        return n


def _residual(b, blocksize, order, out):
    method = b.read(2)
    if method > 1:
        raise FlacError("reserved residual coding method")
    pbits, esc = (4, 15) if method == 0 else (5, 31)
    porder = b.read(4)
    s = b.s
    pos = b.pos
    find = s.find
    for part in range(1 << porder):
        n = (blocksize >> porder) - (order if part == 0 else 0)
        k = int(s[pos:pos + pbits], 2)
        pos += pbits
        if k == esc:
            nb = int(s[pos:pos + 5], 2)
            pos += 5
            for _ in range(n):
                if nb == 0:
                    out.append(0)
                    continue
                v = int(s[pos:pos + nb], 2)
                pos += nb
                out.append(v - (1 << nb) if v >> (nb - 1) else v)
        elif k == 0:
            for _ in range(n):
                q = find("1", pos)
                u = q - pos
                pos = q + 1
                out.append((u >> 1) ^ -(u & 1))
        else:
            for _ in range(n):
                q = find("1", pos)
                u = ((q - pos) << k) | int(s[q + 1:q + 1 + k], 2)
                pos = q + 1 + k
                out.append((u >> 1) ^ -(u & 1))
    b.pos = pos


def _subframe(b, blocksize, bps):
    if b.read(1):
        raise FlacError("subframe padding bit set")
    t = b.read(6)
    wasted = 0
    if b.read(1):
        wasted = b.unary() + 1
        bps -= wasted
    if t == 0:
        out = [b.sread(bps)] * blocksize
    elif t == 1:
        out = [b.sread(bps) for _ in range(blocksize)]
    elif 8 <= t <= 12:
        order = t - 8
        out = [b.sread(bps) for _ in range(order)]
        res = []
        _residual(b, blocksize, order, res)
        if order == 0:
            out = res
        elif order == 1:
            s1 = out[-1]
            for r in res:
                s1 += r
                out.append(s1)
        elif order == 2:
            s2, s1 = out[-2], out[-1]
            for r in res:
                s2, s1 = s1, r + 2 * s1 - s2
                out.append(s1)
        elif order == 3:
            s3, s2, s1 = out[-3], out[-2], out[-1]
            for r in res:
                s3, s2, s1 = s2, s1, r + 3 * s1 - 3 * s2 + s3
                out.append(s1)
        else:
            s4, s3, s2, s1 = out[-4], out[-3], out[-2], out[-1]
            for r in res:
                s4, s3, s2, s1 = s3, s2, s1, r + 4 * s1 - 6 * s2 + 4 * s3 - s4
                out.append(s1)
    elif t >= 32:
        order = t - 31
        out = [b.sread(bps) for _ in range(order)]
        precision = b.read(4) + 1
        if precision == 16:
            raise FlacError("invalid LPC precision")
        shift = b.sread(5)
        if shift < 0:
            raise FlacError("negative LPC shift")
        coefs = [b.sread(precision) for _ in range(order)]
        rc = coefs[::-1]  # rc[0] applies to the oldest sample of the window
        res = []
        _residual(b, blocksize, order, res)
        i = order
        for r in res:
            out.append(r + (sum(map(mul, rc, out[i - order:i])) >> shift))
            i += 1
    else:
        raise FlacError("reserved subframe type %d" % t)
    if wasted:
        out = [x << wasted for x in out]
    return out


def _frame(b, left, right):
    if b.read(14) != 0x3FFE:
        raise FlacError("lost frame sync at bit %d" % (b.pos - 14))
    b.read(1)
    b.read(1)  # blocking strategy
    bs_code = b.read(4)
    sr_code = b.read(4)
    chan = b.read(4)
    ss_code = b.read(3)
    b.read(1)
    # UTF-8 style frame/sample number
    first = b.read(8)
    extra = 0
    while first & (0x80 >> extra):
        extra += 1
    for _ in range(max(extra - 1, 0)):
        b.read(8)
    if bs_code == 6:
        blocksize = b.read(8) + 1
    elif bs_code == 7:
        blocksize = b.read(16) + 1
    elif bs_code >= 8:
        blocksize = 256 << (bs_code - 8)
    elif bs_code in _BLOCK_SIZES:
        blocksize = _BLOCK_SIZES[bs_code]
    else:
        raise FlacError("reserved block size code")
    if sr_code == 12:
        b.read(8)
    elif sr_code in (13, 14):
        b.read(16)
    b.read(8)  # header CRC-8 (the caller checks the hunk CRC instead)
    if ss_code not in _SAMPLE_SIZES:
        raise FlacError("reserved sample size code")
    bps = _SAMPLE_SIZES[ss_code]
    if chan == 1:
        a = _subframe(b, blocksize, bps)
        c = _subframe(b, blocksize, bps)
        l, r = a, c
    elif chan == 8:  # left / side
        l = _subframe(b, blocksize, bps)
        side = _subframe(b, blocksize, bps + 1)
        r = [x - y for x, y in zip(l, side)]
    elif chan == 9:  # side / right
        side = _subframe(b, blocksize, bps + 1)
        r = _subframe(b, blocksize, bps)
        l = [x + y for x, y in zip(side, r)]
    elif chan == 10:  # mid / side
        mid = _subframe(b, blocksize, bps)
        side = _subframe(b, blocksize, bps + 1)
        l, r = [], []
        for m, s in zip(mid, side):
            m = (m << 1) | (s & 1)
            l.append((m + s) >> 1)
            r.append((m - s) >> 1)
    else:
        raise FlacError("unsupported channel assignment %d (stereo expected)" % chan)
    b.pos = (b.pos + 7) & ~7
    b.read(16)  # frame CRC-16
    left.extend(l)
    right.extend(r)


def decode_stereo(data, samples):
    """Decode frames until `samples` per channel are available.

    Returns (left, right, bytes_consumed).
    """
    b = _Bits(data)
    left, right = [], []
    while len(left) < samples:
        _frame(b, left, right)
    return left, right, b.pos // 8
