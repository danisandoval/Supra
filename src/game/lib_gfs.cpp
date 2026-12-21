// Native stand-in for the SDK's GFS file system linked into 0.BIN (docs/porting.md rule 8), after Stratos's and
// Hornet's src/game/lib_gfs.cpp, with directories: Touring Car's files are in 0STC/ and its boot makes that folder
// current. The game reaches GFS through 0.BIN's service table (D0002): 1.BIN's loader 0x060200C0 runs NameToId (+0x0C),
// Open (+0x1C), GetFileSize (+0x34), two settings (+0x70, +0x68), NwFread (+0x48), NwExecOne (+0x5C) until done,
// NwGetStat (+0x58) and Close (+0x20). Here a file comes straight from the CHD and a read completes at once.
//
// Kept from the library, as the oracle's RAM shows it (frame 980): the directory table the game gives GFS_Init is
// filled as the library fills it (24-byte records: FAD, size, unit, gap, file number, attribute 0x80 for a
// directory, then the 12-byte name; "." and ".." first, then the folder's entries in disc order), and the work area's
// current-directory words (+0x98 type, +0x9C table size, +0xA0 table, +0xA4 entries) and error function (+0xB8,
// +0xBC). File ids are positions in the current directory's records; handles are the library's file slots in the
// work area (+0x464, 0xA8 bytes each). Not modelled: the rest of the work area and the slots' contents (masked in a
// RAM compare when it shows them).
#include <algorithm>
#include <cstring>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "game/functions.h"
#include "game/lib.h"

namespace spe::game {

namespace {

constexpr std::uint32_t kSector = cd::kUserSectorBytes;
constexpr std::uint32_t kFadOffset = 150;  // FAD of LBA 0
constexpr std::uint32_t kRecordBytes = 24;
constexpr std::uint8_t kAttrDir = 0x80;
constexpr std::uint32_t kSlots = 0x464, kSlotBytes = 0xA8;  // the work area's file slots (0x0600C878's walk)

// GFS error codes (the library's own numbers, as 0x0600C664 and the others return them).
constexpr int kErrNoName = -9, kErrOpenMax = -5, kErrAlign = -21, kErrDirTbl = -4;

struct Record {
    std::string name;  // "." and ".." for the first two
    std::uint32_t lba = 0, size = 0;
    bool dir = false;
};

struct OpenFile {
    Record rec;
    std::uint32_t sector = 0;   // read position, in sectors
    std::uint32_t done = 0;     // bytes the last NwFread transferred
    std::uint32_t tmode = 0, read_para = 0;
};

struct Gfs {
    cd::SectorSource* disc = nullptr;
    const cd::Iso9660* fs = nullptr;
    std::uint32_t work = 0;
    int open_max = 0;
    std::uint32_t root_lba = 0, root_size = 0;
    std::vector<Record> current;                     // the current directory's records
    std::map<std::uint32_t, std::vector<Record>> loaded;  // by directory table address (GFS_LoadDir)
    std::map<std::uint32_t, OpenFile> open;          // by handle address
    GfsReads reads;                                  // gfs_reads()
};

Gfs& gfs() {
    static Gfs g;
    return g;
}

std::vector<std::uint8_t> read_sectors(std::uint32_t lba, std::uint32_t count) {
    std::vector<std::uint8_t> data(std::size_t(count) * kSector);
    for (std::uint32_t s = 0; s < count; ++s) {
        std::span<std::uint8_t, kSector> out(data.data() + std::size_t(s) * kSector, kSector);
        if (!gfs().disc->read_user_sector(lba + s, out)) sat::fatal("GFS: cannot read sector " + std::to_string(lba + s));
    }
    return data;
}

std::uint32_t le32(const std::uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | std::uint32_t(p[3]) << 24; }

// An ISO9660 directory's records in disc order (records do not cross sectors; a zero length ends a sector).
std::vector<Record> read_dir(std::uint32_t lba, std::uint32_t size) {
    const std::vector<std::uint8_t> d = read_sectors(lba, (size + kSector - 1) / kSector);
    std::vector<Record> out;
    for (std::size_t at = 0; at < size;) {
        const std::uint8_t len = d[at];
        if (len == 0) {
            at = (at / kSector + 1) * kSector;
            continue;
        }
        Record r;
        r.lba = le32(&d[at + 2]);
        r.size = le32(&d[at + 10]);
        r.dir = (d[at + 25] & 2) != 0;
        const std::uint8_t name_len = d[at + 32];
        const char* name = reinterpret_cast<const char*>(&d[at + 33]);
        if (name_len == 1 && name[0] == 0) r.name = ".";
        else if (name_len == 1 && name[0] == 1) r.name = "..";
        else {
            r.name.assign(name, name_len);
            if (const auto semi = r.name.find(';'); semi != std::string::npos) r.name.resize(semi);
        }
        out.push_back(r);
        at += len;
    }
    return out;
}

void write_table(std::uint32_t table, std::uint32_t max, const std::vector<Record>& recs) {
    const std::uint32_t n = std::min<std::uint32_t>(max, std::uint32_t(recs.size()));
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t a = table + i * kRecordBytes;
        const Record& r = recs[i];
        G<uint>(a) = r.lba + kFadOffset;
        G<uint>(a + 4) = r.size;
        G<uint>(a + 8) = r.dir ? kAttrDir : 0;  // unit, gap, file number 0; the attribute
        for (std::uint32_t c = 0; c < 12; ++c) G<byte>(a + 12 + c) = byte(c < r.name.size() ? r.name[c] : 0);
    }
}

// GFS_LoadDir's work: the directory of record `fid` of the current directory into the table `dirtbl` (type, size,
// records). Returns the entries loaded or a negative error.
int load_dir(int fid, std::uint32_t dirtbl) {
    Gfs& g = gfs();
    if (fid < 0 || std::size_t(fid) >= g.current.size() || !g.current[std::size_t(fid)].dir) return kErrNoName;
    const Record& d = g.current[std::size_t(fid)];
    std::vector<Record> recs = read_dir(d.lba, d.size);
    if (mem().r32(dirtbl) != 1) sat::fatal("GFS: directory table type other than names (1)");
    const std::uint32_t max = mem().r32(dirtbl + 4);
    write_table(mem().r32(dirtbl + 8), max, recs);
    if (recs.size() > max) recs.resize(max);
    g.loaded[dirtbl] = recs;
    return int(recs.size());
}

// GFS_SetDir's work: the table becomes current (the work area's words, as the oracle's RAM shows them).
void set_dir(std::uint32_t dirtbl) {
    Gfs& g = gfs();
    const auto it = g.loaded.find(dirtbl);
    if (it == g.loaded.end()) sat::fatal("GFS: SetDir of a table not loaded");
    g.current = it->second;
    G<uint>(g.work + 0x98) = mem().r32(dirtbl);
    G<uint>(g.work + 0x9C) = mem().r32(dirtbl + 4);
    G<uint>(g.work + 0xA0) = mem().r32(dirtbl + 8);
    G<uint>(g.work + 0xA4) = std::uint32_t(g.current.size());
}

OpenFile& file(int h) {
    const auto it = gfs().open.find(std::uint32_t(h));
    if (it == gfs().open.end()) sat::fatal("GFS: not an open handle");
    return it->second;
}

std::string saturn_string(std::uint32_t s, std::size_t max) {
    std::string out;
    for (std::size_t i = 0; i < max; ++i) {
        const char c = char(mem().r8(s + std::uint32_t(i)));
        if (c == 0) break;
        out += c;
    }
    return out;
}

// Transfers up to `sectors` sectors from the file position into `buffer`, at most `bytes` bytes (negative: no
// limit), and moves the position. Returns the bytes transferred: whole sectors, the last one cut by the limit or by
// the file's end (the game loads MOJICG.BIN, 2240 bytes, at 0x25E7F700, 0x940 bytes below VDP2 VRAM's end, and
// MOJIPAL.BIN, 32 bytes, at 0x25F00FE0 near colour RAM's end: GFS copies no bytes past a file).
std::uint32_t transfer(OpenFile& f, std::uint32_t sectors, std::uint32_t buffer, std::int64_t bytes) {
    const std::uint32_t file_sectors = (f.rec.size + kSector - 1) / kSector;
    if (f.sector >= file_sectors) return 0;
    sectors = std::min(sectors, file_sectors - f.sector);
    std::uint32_t n = std::min(sectors * kSector, f.rec.size - f.sector * kSector);
    if (bytes >= 0 && std::uint64_t(bytes) < n) n = std::uint32_t(bytes);
    const std::vector<std::uint8_t> data = read_sectors(f.rec.lba + f.sector, (n + kSector - 1) / kSector);
    copy_to_saturn(buffer, data.data(), n);
    f.sector += (n + kSector - 1) / kSector;
    gfs().reads.sectors += (n + kSector - 1) / kSector;
    return n;
}

}  // namespace

void gfs_attach(cd::SectorSource& disc, const cd::Iso9660& fs) {
    gfs() = Gfs{};
    gfs().disc = &disc;
    gfs().fs = &fs;
    // The root directory's record in the primary volume descriptor (sector 16, offset 156).
    const std::vector<std::uint8_t> pvd = read_sectors(16, 1);
    gfs().root_lba = le32(&pvd[156 + 2]);
    gfs().root_size = le32(&pvd[156 + 10]);
}

GfsReads gfs_reads() { return gfs().reads; }

void copy_to_saturn(std::uint32_t address, const std::uint8_t* data, std::uint32_t size) {
    if (size == 0) return;
    if (std::uint8_t* p = mem().host(address, size)) {
        std::memcpy(p, data, size);
        return;
    }
    for (std::uint32_t i = 0; i < size; ++i) mem().w8(address + i, data[i]);
}

// 0x0600C664: GFS_Init(open_max, work, dirtbl, ?): reads the root directory into the table; with the BIOS's CD
// parameters at 0x06000CCC (byte 1 = 1) it then loads the directory whose root id is the halfword at 0x06000CCE and
// makes it current (0x0600D18C), as the boot of Touring Car does (id 3, 0STC). Returns the current directory's
// entries.
int f_0600c664(int open_max, uint work, Ptr<int> dirtbl, undefined4 param_4) {
    Gfs& g = gfs();
    if (!g.fs) sat::fatal("GFS_Init before a disc was attached");
    G<int>(0x060179bc) = 0;  // the library's first store
    if (open_max < 1 || open_max > 24) return kErrOpenMax;
    if (work & 3) return kErrAlign;
    if (!dirtbl.addr || mem().r32(dirtbl.addr) != 1 || int(mem().r32(dirtbl.addr + 4)) < 2 ||
        mem().r32(dirtbl.addr + 8) == 0)
        return kErrDirTbl;
    g.work = work;
    g.open_max = open_max;
    g.open.clear();
    // The root first (its own record as "." of a parent-less directory), then the boot folder if the BIOS says so.
    g.current = {Record{".", g.root_lba, g.root_size, true}};
    int n = load_dir(0, dirtbl.addr);
    set_dir(dirtbl.addr);
    if (mem().r8(0x06000CCC) == 1) {
        n = load_dir(int(mem().r16(0x06000CCE)), dirtbl.addr);
        if (n < 0) return n;
        set_dir(dirtbl.addr);
    }
    return n;
}

// 0x0600C740: GFS_LoadDir(fid, dirtbl): loads a directory of the current one into the table; returns its entries.
int f_0600c740(undefined4 fid, int dirtbl) { return load_dir(int(fid), std::uint32_t(dirtbl)); }

// 0x0600C7C8: GFS_SetDir(dirtbl): makes a loaded directory current.
void f_0600c7c8(int dirtbl) { set_dir(std::uint32_t(dirtbl)); }

// 0x0600C808: GFS_NameToId(name): the file id of a name in the current directory (12 characters compared), or -9.
int f_0600c808(undefined4 name) {
    const std::string wanted = saturn_string(name, 12);
    const auto& cur = gfs().current;
    for (std::size_t i = 0; i < cur.size(); ++i)
        if (cur[i].name.substr(0, 12) == wanted) return int(i);
    return kErrNoName;
}

// 0x0600C878: closes every open file (the library ends their reads first); returns the current directory's entries.
int f_0600c878() {
    gfs().open.clear();
    return int(gfs().current.size());
}

// 0x0600C8D4: GFS_Open(fid): a handle (a file slot in the work area), or 0 when the id is not in the current
// directory or every slot is in use.
int f_0600c8d4(int fid) {
    Gfs& g = gfs();
    if (fid < 0 || std::size_t(fid) >= g.current.size()) return 0;
    for (int i = 0; i < g.open_max; ++i) {
        const std::uint32_t h = g.work + kSlots + std::uint32_t(i) * kSlotBytes;
        if (g.open.count(h)) continue;
        g.open[h] = OpenFile{g.current[std::size_t(fid)]};
        ++g.reads.files;
        return int(h);
    }
    return 0;
}

// 0x0600C980: GFS_Close(handle).
void f_0600c980(int h) { gfs().open.erase(std::uint32_t(h)); }

// 0x0600CA84: GFS_GetFileSize(handle, &sector_size, &sectors, &last_sector_bytes); null pointers are skipped.
void f_0600ca84(int h, Ptr<int> sector_size, Ptr<int> sectors, Ptr<int> last_bytes) {
    const OpenFile& f = file(h);
    const std::uint32_t n = (f.rec.size + kSector - 1) / kSector;
    if (sector_size) *sector_size = int(kSector);
    if (sectors) *sectors = int(n);
    if (last_bytes) *last_bytes = int(f.rec.size - (n ? (n - 1) * kSector : 0));
}

// 0x0600CB4C: GFS_Load(fid, sector_offset, buffer, bytes): the file from that sector into the buffer, at most
// `bytes` (-1: to the end). Returns the bytes loaded, or a negative error.
int f_0600cb4c(undefined4 fid, int offset, uint buffer, int bytes) {
    const int h = f_0600c8d4(int(fid));
    if (h == 0) return kErrNoName;
    OpenFile& f = file(h);
    f.sector = std::uint32_t(std::max(offset, 0));
    const std::uint32_t n = transfer(f, ~0u / kSector, buffer, bytes);
    f_0600c980(h);
    return int(n);
}

// 0x0600CDC0: GFS_NwCdRead(handle, sectors): starts reading into the CD buffer. Reads complete at once here
// (Stratos's 0x0603797E); the library's error word is left at 0 as its success path leaves it.
void f_0600cdc0(int h, int sectors) {
    (void)file(h);
    (void)sectors;
}

// 0x0600CCE2: GFS_NwFread(handle, sectors, buffer, bytes): starts a read of `sectors` sectors into the buffer, at
// most `bytes` bytes. It completes at once here.
void f_0600cce2(int h, int sectors, undefined4 buffer, undefined4 bytes) {
    OpenFile& f = file(h);
    f.done = transfer(f, std::uint32_t(std::max(sectors, 0)), buffer, std::int32_t(bytes));
}

// 0x0600CE4C: GFS_NwGetStat(handle, &state, &bytes): the read's state (0 none, 1 read; the library's access mode
// word) and the bytes transferred.
void f_0600ce4c(int h, Ptr<undefined4> state, Ptr<undefined4> bytes) {
    const OpenFile& f = file(h);
    *state = 1;
    *bytes = f.done;
}

// 0x0600CED8: GFS_NwExecOne(handle): runs the read a step; 0 when it is complete (always here).
int f_0600ced8(int h) {
    (void)file(h);
    return 0;
}

// 0x0600D046 and 0x0600D0C8: two of a file's read settings (GFS_SetTransPara / GFS_SetReadPara as 1.BIN's loader
// sets them: 1, then the file's sectors); return the old value. Native reads ignore them.
int f_0600d046(int h, undefined4 value) {
    OpenFile& f = file(h);
    return int(std::exchange(f.tmode, value));
}
int f_0600d0c8(int h, undefined4 value) {
    OpenFile& f = file(h);
    return int(std::exchange(f.read_para, value));
}

// 0x0600D156 (service +0x88): a file id offset by the BIOS's CD parameter byte 0x06000CCD when 0x06000CCC is 1.
int f_0600d156(int id)
{
  if (mem().r8(0x06000CCC) == 1) id += int(mem().r8(0x06000CCD));
  return id;
}

// 0x0600D12C: GFS_SetErrFunc(function, object): kept in the work area as the library does. Native reads do not fail.
void f_0600d12c(undefined4 function, undefined4 object) {
    G<uint>(gfs().work + 0xB8) = function;
    G<uint>(gfs().work + 0xBC) = object;
}

}  // namespace spe::game
