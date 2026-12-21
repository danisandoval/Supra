"""Read MAME CHD v5 CD-ROM images. Standard library only.

Supports what the Sega Rally Championship (USA) image uses: the compressed v5 hunk map,
CHT2 track metadata and the CD codecs cdlz (LZMA), cdzl (deflate) and cdfl (FLAC audio).
Every decoded hunk is checked against the CRC16 stored in the map.

Format notes (from MAME src/lib/util/chd.cpp, chdcodec.cpp, cdrom.cpp):
- A hunk is a run of 2448-byte frames: 2352 sector bytes + 96 subcode bytes.
- cdlz/cdzl hunk: ECC bitmap ((frames+7)/8 bytes), base length (2 bytes, or 3 when the
  hunk is >= 64 KiB), base stream (all sectors), then raw-deflate subcode stream. Frames
  flagged in the bitmap had their sync header and ECC P/Q stripped; they are rebuilt.
- cdfl hunk: headerless FLAC frames (2 ch, 16 bit, samples big-endian in the hunk), then
  raw-deflate subcode stream starting right after the last FLAC frame.
- Tracks are padded to a multiple of 4 frames inside the CHD.
"""
import binascii
import hashlib
import lzma
import struct
import sys
import zlib
from array import array

import flac

FRAME_SIZE = 2448
SECTOR_SIZE = 2352
SUBCODE_SIZE = 96
TRACK_PADDING = 4
SYNC = b"\x00" + b"\xff" * 10 + b"\x00"

# Map compression types (chd.cpp).
COMP_TYPE_0, COMP_TYPE_1, COMP_TYPE_2, COMP_TYPE_3 = 0, 1, 2, 3
COMP_NONE, COMP_SELF, COMP_PARENT = 4, 5, 6
COMP_RLE_SMALL, COMP_RLE_LARGE = 7, 8
COMP_SELF_0, COMP_SELF_1, COMP_PARENT_SELF, COMP_PARENT_0, COMP_PARENT_1 = 9, 10, 11, 12, 13


class ChdError(Exception):
    pass


def crc16(data):
    """CRC-16/CCITT-FALSE, as MAME's crc16_creator."""
    return binascii.crc_hqx(data, 0xFFFF)


class BitReader:
    """MSB-first bit reader over a byte string; reads past the end return zeros."""

    def __init__(self, data):
        self.s = bin(int.from_bytes(data, "big"))[2:].zfill(8 * len(data)) if data else ""
        self.pos = 0

    def read(self, n):
        if n == 0:
            return 0
        v = self.s[self.pos:self.pos + n]
        self.pos += n
        if len(v) < n:
            v = v.ljust(n, "0")
        return int(v, 2)

    def peek(self, n):
        v = self.s[self.pos:self.pos + n]
        if len(v) < n:
            v = v.ljust(n, "0")
        return int(v, 2)


def huffman_import_rle(bits, numcodes=16, maxbits=8):
    """MAME huffman_context_base::import_tree_rle + assign_canonical_codes.

    Returns a lookup table indexed by the next `maxbits` bits: (symbol, code length).
    """
    numbits = 5 if maxbits >= 16 else 4 if maxbits >= 8 else 3
    lengths = []
    while len(lengths) < numcodes:
        nodebits = bits.read(numbits)
        if nodebits != 1:
            lengths.append(nodebits)
            continue
        nodebits = bits.read(numbits)
        if nodebits == 1:
            lengths.append(1)
        else:
            lengths.extend([nodebits] * (bits.read(numbits) + 3))
    if len(lengths) != numcodes:
        raise ChdError("huffman tree: wrong node count")
    histo = [0] * 33
    for n in lengths:
        histo[n] += 1
    cur = 0
    for codelen in range(32, 0, -1):
        nxt = (cur + histo[codelen]) >> 1
        if codelen != 1 and nxt * 2 != cur + histo[codelen]:
            raise ChdError("huffman tree: inconsistent code lengths")
        histo[codelen] = cur
        cur = nxt
    table = [None] * (1 << maxbits)
    for sym, n in enumerate(lengths):
        if n > 0:
            code = histo[n]
            histo[n] += 1
            shift = maxbits - n
            for i in range(code << shift, (code + 1) << shift):
                table[i] = (sym, n)
    return table


def huffman_decode_one(bits, table, maxbits=8):
    entry = table[bits.peek(maxbits)]
    if entry is None:
        raise ChdError("huffman: invalid code")
    bits.pos += entry[1]
    return entry[0]


# ---- CD ECC (P/Q parity) regeneration, MODE1 ------------------------------------------

_ECC_F = [((i << 1) ^ (0x11D if i & 0x80 else 0)) & 0xFF for i in range(256)]
_ECC_B = [0] * 256
for _i in range(256):
    _ECC_B[_i ^ _ECC_F[_i]] = _i


def _ecc_block(sector, major_count, minor_count, major_mult, minor_inc, dest):
    src_base = 0x0C
    size = major_count * minor_count
    f, b = _ECC_F, _ECC_B
    for major in range(major_count):
        index = (major >> 1) * major_mult + (major & 1)
        ecc_a = ecc_b = 0
        for _ in range(minor_count):
            temp = sector[src_base + index]
            index += minor_inc
            if index >= size:
                index -= size
            ecc_a = f[ecc_a ^ temp]
            ecc_b ^= temp
        ecc_a = b[f[ecc_a] ^ ecc_b]
        sector[dest + major] = ecc_a
        sector[dest + major + major_count] = ecc_a ^ ecc_b


def ecc_generate(sector):
    """Rebuild P and Q parity of a MODE1 sector in place (bytearray of 2352)."""
    _ecc_block(sector, 86, 24, 2, 86, 0x81C)
    _ecc_block(sector, 52, 43, 86, 88, 0x8C8)


# ---- codecs -----------------------------------------------------------------------------

def _inflate_raw(data, outlen):
    d = zlib.decompressobj(-15)
    out = d.decompress(data, outlen)
    if len(out) < outlen:
        out += bytes(outlen - len(out))
    return out


def _lzma_raw(data, outlen, hunkbytes):
    # chd_lzma_decompressor: LZMA1, level 8 properties (lc=3 lp=0 pb=2), no header.
    dict_size = max(1 << 12, 1 << (max(hunkbytes, 1) - 1).bit_length())
    d = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[
        {"id": lzma.FILTER_LZMA1, "dict_size": dict_size, "lc": 3, "lp": 0, "pb": 2}])
    out = d.decompress(data, outlen)
    if len(out) != outlen:
        raise ChdError("cdlz: LZMA produced %d of %d bytes" % (len(out), outlen))
    return out


def _reassemble(sectors, subcodes, frames, ecc_bitmap):
    out = bytearray(frames * FRAME_SIZE)
    for f in range(frames):
        sec = bytearray(sectors[f * SECTOR_SIZE:(f + 1) * SECTOR_SIZE])
        if ecc_bitmap is not None and ecc_bitmap[f // 8] & (1 << (f % 8)):
            sec[0:12] = SYNC
            ecc_generate(sec)
        o = f * FRAME_SIZE
        out[o:o + SECTOR_SIZE] = sec
        out[o + SECTOR_SIZE:o + FRAME_SIZE] = subcodes[f * SUBCODE_SIZE:(f + 1) * SUBCODE_SIZE]
    return bytes(out)


def _cd_decompress(src, destlen, base):
    frames = destlen // FRAME_SIZE
    complen_bytes = 2 if destlen < 65536 else 3
    ecc_bytes = (frames + 7) // 8
    header = ecc_bytes + complen_bytes
    base_len = int.from_bytes(src[ecc_bytes:header], "big")
    sector_bytes = frames * SECTOR_SIZE
    if base == "lzma":
        sectors = _lzma_raw(src[header:header + base_len], sector_bytes, sector_bytes)
    else:
        sectors = _inflate_raw(src[header:header + base_len], sector_bytes)
    subcodes = _inflate_raw(src[header + base_len:], frames * SUBCODE_SIZE)
    return _reassemble(sectors, subcodes, frames, src[:ecc_bytes])


def _cd_flac_decompress(src, destlen):
    frames = destlen // FRAME_SIZE
    samples = frames * SECTOR_SIZE // 4
    left, right, consumed = flac.decode_stereo(src, samples)
    pcm = array("h", bytes(4 * samples))
    pcm[0::2] = array("h", left[:samples])
    pcm[1::2] = array("h", right[:samples])
    if sys.byteorder == "little":
        pcm.byteswap()  # CHD stores CD audio big-endian
    subcodes = _inflate_raw(src[consumed:], frames * SUBCODE_SIZE)
    return _reassemble(pcm.tobytes(), subcodes, frames, None)


CODECS = {
    b"cdlz": lambda src, n: _cd_decompress(src, n, "lzma"),
    b"cdzl": lambda src, n: _cd_decompress(src, n, "zlib"),
    b"cdfl": _cd_flac_decompress,
}


# ---- the file ---------------------------------------------------------------------------

class Track:
    def __init__(self, number, ttype, frames, pregap, pgtype, start_frame):
        self.number = number
        self.type = ttype            # MODE1_RAW, AUDIO, ...
        self.frames = frames         # includes the pregap when pgtype starts with V
        self.pregap = pregap
        self.pgtype = pgtype
        self.start_frame = start_frame  # first frame inside the CHD

    @property
    def is_audio(self):
        return self.type == "AUDIO"

    def __repr__(self):
        return "Track(%d %s frames=%d pregap=%d start=%d)" % (
            self.number, self.type, self.frames, self.pregap, self.start_frame)


class ChdFile:
    def __init__(self, path):
        self.path = path
        self.f = open(path, "rb")
        h = self.f.read(124)
        if h[:8] != b"MComprHD":
            raise ChdError("not a CHD file")
        length, version = struct.unpack(">II", h[8:16])
        if version != 5:
            raise ChdError("only CHD v5 is supported (got v%d)" % version)
        self.compressors = [h[16 + 4 * i:20 + 4 * i] for i in range(4)]
        self.logical_bytes, self.map_offset, self.meta_offset = struct.unpack(">QQQ", h[32:56])
        self.hunk_bytes, self.unit_bytes = struct.unpack(">II", h[56:64])
        self.raw_sha1 = h[64:84].hex()
        self.sha1 = h[84:104].hex()
        self.parent_sha1 = h[104:124].hex()
        if any(h[104:124]):
            raise ChdError("CHDs with a parent are not supported")
        self.hunk_count = (self.logical_bytes + self.hunk_bytes - 1) // self.hunk_bytes
        self.frames_per_hunk = self.hunk_bytes // FRAME_SIZE
        self.metadata = self._read_metadata()
        self.tracks = self._parse_tracks()
        self.map = self._decode_map()

    def close(self):
        self.f.close()

    def _read_metadata(self):
        out = []
        off = self.meta_offset
        while off:
            self.f.seek(off)
            tag, flags_len, nxt = struct.unpack(">4sIQ", self.f.read(16))
            out.append((tag, self.f.read(flags_len & 0xFFFFFF)))
            off = nxt
        return out

    def _parse_tracks(self):
        tracks = []
        start = 0
        for tag, data in self.metadata:
            if tag != b"CHT2":
                continue
            fields = dict(kv.split(":", 1) for kv in data.rstrip(b"\x00").decode("ascii").split())
            frames = int(fields["FRAMES"])
            tracks.append(Track(int(fields["TRACK"]), fields["TYPE"], frames,
                                int(fields.get("PREGAP", 0)), fields.get("PGTYPE", ""), start))
            start += (frames + TRACK_PADDING - 1) // TRACK_PADDING * TRACK_PADDING
        if not tracks:
            raise ChdError("no CHT2 track metadata (not a CD image?)")
        if start * FRAME_SIZE != self.logical_bytes:
            raise ChdError("track layout (%d frames) does not match logical size" % start)
        return tracks

    def _decode_map(self):
        self.f.seek(self.map_offset)
        raw = self.f.read(16)
        map_bytes = int.from_bytes(raw[0:4], "big")
        first_offs = int.from_bytes(raw[4:10], "big")
        map_crc = int.from_bytes(raw[10:12], "big")
        length_bits, self_bits, parent_bits = raw[12], raw[13], raw[14]
        bits = BitReader(self.f.read(map_bytes))
        table = huffman_import_rle(bits)

        comps = []
        last = 0
        rep = 0
        for _ in range(self.hunk_count):
            if rep > 0:
                comps.append(last)
                rep -= 1
                continue
            val = huffman_decode_one(bits, table)
            if val == COMP_RLE_SMALL:
                comps.append(last)
                rep = 2 + huffman_decode_one(bits, table)
            elif val == COMP_RLE_LARGE:
                comps.append(last)
                rep = 2 + 16 + (huffman_decode_one(bits, table) << 4)
                rep += huffman_decode_one(bits, table)
            else:
                comps.append(val)
                last = val

        entries = []
        rawmap = bytearray()
        cur = first_offs
        last_self = 0
        last_parent = 0
        hb, ub = self.hunk_bytes, self.unit_bytes
        for hunk, comp in enumerate(comps):
            offset, length, crc = cur, 0, 0
            if comp <= COMP_TYPE_3:
                length = bits.read(length_bits)
                cur += length
                crc = bits.read(16)
            elif comp == COMP_NONE:
                length = hb
                cur += length
                crc = bits.read(16)
            elif comp == COMP_SELF:
                last_self = offset = bits.read(self_bits)
            elif comp == COMP_PARENT:
                last_parent = offset = bits.read(parent_bits)
            elif comp in (COMP_SELF_0, COMP_SELF_1):
                if comp == COMP_SELF_1:
                    last_self += 1
                comp = COMP_SELF
                offset = last_self
            elif comp == COMP_PARENT_SELF:
                comp = COMP_PARENT
                last_parent = offset = hunk * hb // ub
            elif comp in (COMP_PARENT_0, COMP_PARENT_1):
                if comp == COMP_PARENT_1:
                    last_parent += hb // ub
                comp = COMP_PARENT
                offset = last_parent
            else:
                raise ChdError("map: bad compression type %d at hunk %d" % (comp, hunk))
            entries.append((comp, length, offset, crc))
            rawmap += bytes([comp]) + length.to_bytes(3, "big") + offset.to_bytes(6, "big") \
                + crc.to_bytes(2, "big")
        if crc16(bytes(rawmap)) != map_crc:
            raise ChdError("map CRC mismatch")
        return entries

    def read_hunk(self, hunk):
        """Decoded hunk bytes (CHD-internal form: audio samples big-endian)."""
        comp, length, offset, crc = self.map[hunk]
        if comp == COMP_SELF:
            return self.read_hunk(offset)
        if comp == COMP_PARENT:
            raise ChdError("hunk %d needs a parent CHD" % hunk)
        self.f.seek(offset)
        src = self.f.read(length)
        if comp == COMP_NONE:
            data = src
        else:
            codec = CODECS.get(self.compressors[comp])
            if codec is None:
                raise ChdError("unsupported codec %r" % self.compressors[comp])
            data = codec(src, self.hunk_bytes)
        if crc16(data) != crc:
            raise ChdError("hunk %d (%s) CRC16 mismatch" % (
                hunk, self.compressors[comp].decode() if comp <= COMP_TYPE_3 else "raw"))
        return data

    def raw_sha1_of(self, hunks_in_order):
        """SHA1 over logical bytes, given an iterable of every hunk's data in order."""
        h = hashlib.sha1()
        remaining = self.logical_bytes
        for data in hunks_in_order:
            take = min(remaining, len(data))
            h.update(data[:take])
            remaining -= take
        return h.hexdigest()
