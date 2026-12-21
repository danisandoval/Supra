// Native stand-in for the BIOS backup-memory library (BUP), which the game reaches through the vector table whose
// address the BIOS keeps at 0x06000354 (docs/porting.md rule 7). From Stratos (src/game/lib_bup.cpp), brought over from
// Hornet (Daytona) without Stratos's replay side file; that side file (the odd steps' pads of a ghost saved at 60,
// lib.h) since added back for this game's 8-byte entries. Which BUP calls Touring Car makes (it loads
// BUPINIT.BIN to 0x06002400) is checked when the boot reaches them.
//
// Devices: 0 = internal backup memory (32 KB, 64-byte blocks), 1 = backup cartridge (512 KB, 512-byte blocks). Both
// start from a save-RAM image (bup_load_image) when one is given, as the oracle's BizHawk/Mednafen keeps them;
// without one the internal memory starts empty and there is no cartridge. Saves live in a native list for the run;
// `play` writes them back to its own save file (bup_save_image, bup_on_change), never to the oracle's pinned
// image, and `run` never writes. Not modelled: the library code the BIOS copies into the game's library
// area (a RAM compare masks that area).
//
// Image layout (Mednafen's .SaveRAM, checked on the oracle's): the internal memory's 32 KB, then the cartridge's
// 512 KB, then 12 bytes of other state, each memory one byte per backup byte (the Saturn sees them on odd
// addresses; no padding in the file). Each memory is BIOS-formatted: block 0 repeats "BackUpRam Format", blocks 0
// and 1 are reserved. A save's first block starts with 0x80000000; the other blocks start with 4 bytes of 0. After
// those 4 bytes, the save's blocks in order carry one stream: name (11), language (1), comment (10), date (4,
// minutes since 1980), data size (4), the numbers of its other blocks (2 bytes each, ending with 0), then the data.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "game/functions.h"
#include "game/lib.h"
#include "sat/snapshot.h"

namespace spe::game {

namespace {

constexpr std::uint32_t kVectorBase = 0x06000354;
constexpr std::uint32_t kTableOffset = 0x100;  // the native table sits in the library area, after the header
// The code addresses the table entries name: native routines in BIOS ROM space, past the BIOS slots' routines
// (sat::bios_routine_address, 0x1000-0x11FF), where no game image lies. Inside the library buffer they could land on
// an overlay's bytes or an overlay function's address: Supra's game passes 0x0606E000, where SRCSCARU and TITLEUSA
// load (the real BIOS copies its library code over that buffer).
constexpr std::uint32_t kEntryBase = 0x00002000;

// Results (the SDK's BUP_* codes).
constexpr std::uint32_t kOk = 0, kNoDevice = 1, kNotFound = 5, kFound = 6;

constexpr std::uint32_t kReservedBlocks = 2;
constexpr std::uint32_t kHeaderBytes = 30;  // name, language, comment, date, size at the start of a save's stream
constexpr std::uint32_t kStartMark = 0x80000000u;

struct Save {
    std::vector<std::uint8_t> dir;  // the 34-byte directory entry (name 12, comment 11, language, date, size,
                                    // blocks)
    std::vector<std::uint8_t> data;
};

struct Device {
    bool present;
    std::uint32_t block_size, blocks;
    std::map<std::string, Save> saves;
    std::vector<std::uint8_t> format;  // the reserved blocks as loaded (written back unchanged)
};

Device& device(std::uint32_t d) {
    static Device devices[2] = {{true, 64, 512, {}, {}}, {false, 512, 1024, {}, {}}};
    return devices[d & 1];
}

constexpr std::uint32_t kInternalBytes = 0x8000, kCartridgeBytes = 0x80000, kTrailerBytes = 12;
std::vector<std::uint8_t> g_trailer(kTrailerBytes);  // the image's other state, as loaded
std::function<void()> g_on_change;
bool g_has_slot = false;  // the image had a cartridge slot (written back in the same layout)

// The odd steps' pad entries (lib.h, Stratos D0007 step 4): by the address of the even entry they follow; and per save
// written from game memory, the entries that fell in its data (offsets from the data's start) with a hash of the data
// they belong to.
std::map<std::uint32_t, OddPadEntry> g_odd;
struct SaveSide {
    std::uint64_t hash = 0;
    std::vector<std::pair<std::uint32_t, OddPadEntry>> entries;
};
std::map<std::string, SaveSide> g_save_side;  // by "device:name"
OddPadTick g_tick;

std::uint64_t fnv64(const std::vector<std::uint8_t>& bytes) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (const std::uint8_t b : bytes) h = (h ^ b) * 0x100000001b3ull;
    return h;
}

std::string side_key(std::uint32_t dev, const std::string& name) { return std::to_string(dev & 1) + ":" + name; }

// The side file (Stratos's stratos.pads, with this game's 8-byte entries): "SUPRA-ODD-PADS 1\n", then per save the
// key's length (u32) and bytes, the data's hash (u64), the entry count (u32), each entry's offset (u32) and its 8
// bytes. Little-endian.
constexpr char kSideMagic[] = "SUPRA-ODD-PADS 1\n";

void changed() {
    if (g_on_change) g_on_change();
}

bool present(std::uint32_t d) { return d < 2 && device(d).present; }

std::string name_at(std::uint32_t a) {
    std::string s;
    for (std::uint32_t i = 0; i < 11; ++i) {
        const char c = char(mem().r8(a + i));
        if (!c) break;
        s += c;
    }
    return s;
}

// Blocks a save of `bytes` takes: its stream (header, block list with its end mark, data) in blocks of
// block_size - 4 usable bytes.
std::uint32_t blocks_for(const Device& dev, std::uint32_t bytes) {
    const std::uint32_t usable = dev.block_size - 4;
    std::uint32_t n = 1;
    while (n * usable < kHeaderBytes + 2 * n + bytes) ++n;
    return n;
}

std::uint32_t used_blocks(const Device& dev) {
    std::uint32_t n = 0;
    for (const auto& [name, save] : dev.saves) n += blocks_for(dev, std::uint32_t(save.data.size()));
    return n;
}

std::uint32_t be32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3];
}

// The saves of one formatted memory image (`size` bytes) into `dev`. False when it is not formatted.
bool parse_memory(const std::uint8_t* img, std::uint32_t size, Device& dev) {
    static const char kFormat[] = "BackUpRam Format";
    for (std::uint32_t i = 0; i < 16; ++i)
        if (img[i] != std::uint8_t(kFormat[i])) return false;
    const std::uint32_t bs = dev.block_size, usable = bs - 4;
    for (std::uint32_t b = kReservedBlocks; b < size / bs; ++b) {
        if (be32(img + b * bs) != kStartMark) continue;
        std::vector<std::uint32_t> chain{b};  // the save's blocks in stream order
        bool ok = true;
        auto at = [&](std::uint32_t k) -> int {
            const std::uint32_t chunk = k / usable;
            if (chunk >= chain.size() || chain[chunk] >= size / bs) return -1;
            return img[chain[chunk] * bs + 4 + k % usable];
        };
        auto u16 = [&](std::uint32_t k) -> int {
            const int hi = at(k), lo = at(k + 1);
            return hi < 0 || lo < 0 ? -1 : hi << 8 | lo;
        };
        std::uint32_t k = kHeaderBytes;
        for (;;) {
            const int next = u16(k);
            k += 2;
            if (next < 0) {
                ok = false;
                break;
            }
            if (next == 0) break;
            chain.push_back(std::uint32_t(next));
        }
        std::uint8_t header[kHeaderBytes];
        for (std::uint32_t i = 0; ok && i < kHeaderBytes; ++i) {
            const int v = at(i);
            if (v < 0) ok = false;
            else header[i] = std::uint8_t(v);
        }
        if (!ok) continue;
        Save save;
        const std::uint32_t data_size = be32(header + 26);
        save.data.resize(data_size);
        for (std::uint32_t i = 0; ok && i < data_size; ++i) {
            const int v = at(k + i);
            if (v < 0) ok = false;
            else save.data[i] = std::uint8_t(v);
        }
        if (!ok) continue;
        // Directory entry as the game's BupDir: name + NUL, comment + NUL, language, date, size, blocks.
        save.dir.assign(34, 0);
        for (std::uint32_t i = 0; i < 11; ++i) save.dir[i] = header[i];
        for (std::uint32_t i = 0; i < 10; ++i) save.dir[12 + i] = header[12 + i];
        save.dir[23] = header[11];
        for (std::uint32_t i = 0; i < 8; ++i) save.dir[24 + i] = header[22 + i];
        save.dir[32] = std::uint8_t(chain.size() >> 8);
        save.dir[33] = std::uint8_t(chain.size());
        std::string name;
        for (std::uint32_t i = 0; i < 11 && header[i]; ++i) name += char(header[i]);
        dev.saves[name] = std::move(save);
    }
    dev.format.assign(img, img + kReservedBlocks * bs);
    return true;
}

// One memory image (`size` bytes) from `dev`'s saves: the reserved blocks, then each save's stream (header, the
// numbers of its other blocks ending with 0, data) in block_size - 4 byte pieces after each block's 4-byte mark.
bool write_memory(const Device& dev, std::uint8_t* img, std::uint32_t size) {
    const std::uint32_t bs = dev.block_size, usable = bs - 4;
    std::fill(img, img + size, std::uint8_t(0));
    if (!dev.present) return true;
    if (dev.format.size() == kReservedBlocks * bs) {
        std::copy(dev.format.begin(), dev.format.end(), img);
    } else {
        static const char kFormat[] = "BackUpRam Format";
        for (std::uint32_t i = 0; i < bs; ++i) img[i] = std::uint8_t(kFormat[i % 16]);
    }
    std::uint32_t next_free = kReservedBlocks;
    for (const auto& [name, save] : dev.saves) {
        const std::uint32_t n = blocks_for(dev, std::uint32_t(save.data.size()));
        if (next_free + n > size / bs) return false;
        std::vector<std::uint32_t> chain(n);
        for (std::uint32_t i = 0; i < n; ++i) chain[i] = next_free + i;
        next_free += n;
        std::vector<std::uint8_t> stream(kHeaderBytes, 0);
        const auto& d = save.dir;
        for (std::uint32_t i = 0; i < 11; ++i) stream[i] = d[i];
        stream[11] = d[23];
        for (std::uint32_t i = 0; i < 10; ++i) stream[12 + i] = d[12 + i];
        for (std::uint32_t i = 0; i < 8; ++i) stream[22 + i] = d[24 + i];
        for (std::uint32_t i = 1; i < n; ++i) {
            stream.push_back(std::uint8_t(chain[i] >> 8));
            stream.push_back(std::uint8_t(chain[i]));
        }
        stream.push_back(0);
        stream.push_back(0);
        stream.insert(stream.end(), save.data.begin(), save.data.end());
        for (std::uint32_t k = 0; k < stream.size(); ++k)
            img[chain[k / usable] * bs + 4 + k % usable] = stream[k];
        img[chain[0] * bs] = 0x80;  // the start mark; the other blocks start with 4 bytes of 0
    }
    return true;
}

std::uint32_t bup_selpart(std::uint32_t dev, std::uint32_t, std::uint32_t, std::uint32_t) {
    return present(dev) ? kOk : kNoDevice;
}

std::uint32_t bup_format(std::uint32_t dev, std::uint32_t, std::uint32_t, std::uint32_t) {
    if (!present(dev)) return kNoDevice;
    device(dev).saves.clear();
    const std::string prefix = side_key(dev, "");
    for (auto it = g_save_side.begin(); it != g_save_side.end();)
        it = it->first.compare(0, prefix.size(), prefix) == 0 ? g_save_side.erase(it) : std::next(it);
    changed();
    return kOk;
}

// Stat(device, data_size, &stat): sizes of the device and how many saves of data_size still fit.
std::uint32_t bup_stat(std::uint32_t dev, std::uint32_t data_size, std::uint32_t stat, std::uint32_t) {
    if (!present(dev)) return kNoDevice;
    const Device& d = device(dev);
    const std::uint32_t free_blocks = d.blocks - kReservedBlocks - used_blocks(d);
    // The free size is what one save could hold: each block's bytes after its 4-byte mark, less the stream's
    // header (30) and a 2-byte block number per block (checked on the oracle: 467 free 64-byte blocks report
    // 27056, 1022 free 512-byte blocks 517102).
    const std::uint32_t free_size = free_blocks ? free_blocks * (d.block_size - 6) - kHeaderBytes : 0;
    const std::uint32_t values[6] = {d.blocks * d.block_size, d.blocks, d.block_size, free_size,
                                     free_blocks, data_size ? free_blocks / blocks_for(d, data_size) : 0};
    for (std::uint32_t i = 0; i < 6; ++i) G<uint>(stat + i * 4) = values[i];
    return kOk;
}

// Write(device, &dir, data, no_overwrite): dir holds the name (12), comment (11), language, date and data size.
std::uint32_t bup_write(std::uint32_t dev, std::uint32_t dir, std::uint32_t data, std::uint32_t no_overwrite) {
    if (!present(dev)) return kNoDevice;
    auto& saves = device(dev).saves;
    const std::string name = name_at(dir);
    if (no_overwrite && saves.count(name)) return kFound;
    Save save;
    save.dir.resize(34);
    for (std::uint32_t i = 0; i < 34; ++i) save.dir[i] = mem().r8(dir + i);
    const std::uint32_t size = G<uint>(dir + 28);
    save.data.resize(size);
    for (std::uint32_t i = 0; i < size; ++i) save.data[i] = mem().r8(data + i);
    // The odd steps' pad entries that belong to the data (a ghost recorded at 60), kept with its hash.
    SaveSide side;
    side.hash = fnv64(save.data);
    for (auto it = g_odd.lower_bound(data); it != g_odd.end() && it->first < data + size; ++it)
        side.entries.emplace_back(it->first - data, it->second);
    if (side.entries.empty()) g_save_side.erase(side_key(dev, name));
    else g_save_side[side_key(dev, name)] = std::move(side);
    saves[name] = std::move(save);
    changed();
    return kOk;
}

// Read(device, name, data).
std::uint32_t bup_read(std::uint32_t dev, std::uint32_t name, std::uint32_t data, std::uint32_t) {
    if (!present(dev)) return kNoDevice;
    const auto& saves = device(dev).saves;
    const auto it = saves.find(name_at(name));
    if (it == saves.end()) return kNotFound;
    const std::uint32_t size = std::uint32_t(it->second.data.size());
    copy_to_saturn(data, it->second.data.data(), size);
    // The odd steps' pad entries saved with this data, when it is still the data they belong to.
    odd_pad_clear(data, size);
    const auto side = g_save_side.find(side_key(dev, it->first));
    if (side != g_save_side.end() && side->second.hash == fnv64(it->second.data))
        for (const auto& [offset, e] : side->second.entries)
            if (offset < size) g_odd[data + offset] = e;
    return kOk;
}

// Delete(device, name).
std::uint32_t bup_delete(std::uint32_t dev, std::uint32_t name, std::uint32_t, std::uint32_t) {
    if (!present(dev)) return kNoDevice;
    const std::string key = name_at(name);
    if (!device(dev).saves.erase(key)) return kNotFound;
    g_save_side.erase(side_key(dev, key));
    changed();
    return kOk;
}

// SetDate(&date): packs {year - 1980, month, day, hour, minute, weekday} into minutes since 1980-01-01.
std::uint32_t bup_setdate(std::uint32_t date, std::uint32_t, std::uint32_t, std::uint32_t) {
    const unsigned year = 1980u + mem().r8(date), month = mem().r8(date + 1), day = mem().r8(date + 2);
    const unsigned hour = mem().r8(date + 3), minute = mem().r8(date + 4);
    static const unsigned before_month[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    std::uint32_t days = 0;
    for (unsigned y = 1980; y < year; ++y) days += (y % 4 == 0) ? 366 : 365;
    if (month >= 1 && month <= 12) days += before_month[month - 1] + ((month > 2 && year % 4 == 0) ? 1 : 0);
    days += day ? day - 1 : 0;
    return (days * 24 + hour) * 60 + minute;
}

// Dir(device, name, table_size, &table): the saves whose names start with `name` (the library compares the given
// name's length), in name order; up to table_size BupDir entries (36 bytes: name 12, comment 11, language, date,
// data size, blocks, padding) written to the table. Returns the count, negated when the table was too small. An
// absent device has no saves: 0 (not BUP_NON; Touring Car asks device 1 with no cartridge and, in the oracle, goes
// on to make its save on device 0: 0x06045ED4 = 0 at frame 980, local/oracle/gate0).
std::uint32_t bup_dir(std::uint32_t dev, std::uint32_t name, std::uint32_t table_size, std::uint32_t table) {
    if (!present(dev)) return 0;
    const std::string prefix = name_at(name);
    std::uint32_t count = 0;
    for (const auto& [key, save] : device(dev).saves) {
        if (key.compare(0, prefix.size(), prefix) != 0) continue;
        if (count < (table_size & 0xffff)) {
            const std::uint32_t entry = table + count * 36;
            copy_to_saturn(entry, save.dir.data(), std::uint32_t(save.dir.size()));
            mem().w8(entry + 34, 0);
            mem().w8(entry + 35, 0);
        }
        ++count;
    }
    return count > (table_size & 0xffff) ? std::uint32_t(-std::int32_t(count)) : count;
}

std::uint32_t bup_unported(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
    sat::fatal("the game called a backup-library function the port does not provide yet (Verify or GetDate)");
}

}  // namespace

bool bup_load_image(const std::string& path, std::string& error) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return true;  // no image: empty internal memory, no cartridge
    std::vector<std::uint8_t> img(kInternalBytes + kCartridgeBytes + kTrailerBytes);
    const std::size_t got = std::fread(img.data(), 1, img.size(), f);
    std::fclose(f);
    img.resize(got);
    if (!bup_load_bytes(img, error)) return error = path + ": " + error, false;
    return true;
}

// Two layouts: with a cartridge slot (32 KB + 512 KB + 12, Stratos's and Hornet's oracles) and without one (32 KB +
// 12: Supra's oracle runs with no cartridge, CLAUDE.md day-0 answers).
bool bup_load_bytes(const std::vector<std::uint8_t>& img, std::string& error) {
    const bool has_slot = img.size() >= kInternalBytes + kCartridgeBytes;
    if (img.size() < kInternalBytes) return error = "shorter than a save-RAM image (32 KB)", false;
    Device& internal = device(0);
    Device& cartridge = device(1);
    internal.saves.clear();
    cartridge.saves.clear();
    cartridge.format.clear();
    if (!parse_memory(img.data(), kInternalBytes, internal))
        return error = "the internal backup memory is not formatted", false;
    cartridge.present = has_slot && parse_memory(img.data() + kInternalBytes, kCartridgeBytes, cartridge);
    g_has_slot = has_slot;
    const std::size_t trailer = has_slot ? kInternalBytes + kCartridgeBytes : kInternalBytes;
    g_trailer.assign(kTrailerBytes, 0);
    for (std::size_t i = 0; i < kTrailerBytes && trailer + i < img.size(); ++i) g_trailer[i] = img[trailer + i];
    return true;
}

bool bup_save_image(std::vector<std::uint8_t>& img, std::string& error) {
    const std::size_t trailer = g_has_slot ? kInternalBytes + kCartridgeBytes : kInternalBytes;
    img.assign(trailer + kTrailerBytes, 0);
    if (!write_memory(device(0), img.data(), kInternalBytes))
        return error = "the internal backup memory's saves do not fit", false;
    if (g_has_slot && !write_memory(device(1), img.data() + kInternalBytes, kCartridgeBytes))
        return error = "the backup cartridge's saves do not fit", false;
    std::copy(g_trailer.begin(), g_trailer.end(), img.begin() + std::ptrdiff_t(trailer));
    return true;
}

void bup_on_change(std::function<void()> callback) { g_on_change = std::move(callback); }

std::size_t bup_save_count(std::uint32_t dev) { return present(dev) ? device(dev).saves.size() : 0; }

void bup_init(std::uint32_t library, std::uint32_t work, std::uint32_t config) {
    // Table entries 1..10 (offsets 0x04..0x28): SelPart, Format, Stat, Write, Read, Delete, Dir, Verify, GetDate,
    // SetDate.
    static const sat::Thunk entries[11] = {bup_unported, bup_selpart, bup_format,   bup_stat,     bup_write,  bup_read,
                                           bup_delete,   bup_dir,      bup_unported, bup_unported, bup_setdate};
    static const char* const names[11] = {"BUP (none)", "BUP_SelPart", "BUP_Format",  "BUP_Stat",
                                          "BUP_Write",  "BUP_Read",    "BUP_Delete",  "BUP_Dir",
                                          "BUP_Verify", "BUP_GetDate", "BUP_SetDate"};
    const std::uint32_t table = library + kTableOffset;
    for (std::uint32_t i = 0; i < 11; ++i) {
        const std::uint32_t entry = kEntryBase + i * 4;
        sat::machine().register_code(entry, entries[i], names[i]);
        G<uint>(table + i * 4) = entry;
    }
    G<uint>(kVectorBase) = table;
    // Device configuration, 3 x {unit id, partitions}: internal memory, the cartridge when present, no external
    // drive. (The game does not read it.)
    const std::uint16_t cfg[6] = {1, 1, std::uint16_t(device(1).present ? 2 : 0), std::uint16_t(device(1).present ? 1 : 0),
                                  0, 0};
    for (std::uint32_t i = 0; i < 6; ++i) G<ushort>(config + i * 2) = cfg[i];
}

void bup_state_part() {
    sat::add_state_value("bup internal", device(0));
    sat::add_state_value("bup cartridge", device(1));
    sat::add_state_value("bup trailer", g_trailer);
    sat::add_state_value("bup odd pads", g_odd);  // (Stratos D0007 step 4; host side, empty unless a race ran at 60)
    sat::add_state_value("bup odd pads of saves", g_save_side);
    sat::add_state_value("odd pads tick", g_tick);
}

// ---- The odd steps' pad entries (lib.h) ----

void odd_pad_set(std::uint32_t at, const OddPadEntry& entry) { g_odd[at] = entry; }

bool odd_pad_find(std::uint32_t at, OddPadEntry& out) {
    const auto it = g_odd.find(at);
    if (it == g_odd.end()) return false;
    out = it->second;
    return true;
}

void odd_pad_clear(std::uint32_t at, std::uint32_t bytes) {
    if (g_odd.empty()) return;
    g_odd.erase(g_odd.lower_bound(at), g_odd.lower_bound(at + bytes));
}

void odd_pad_copy(std::uint32_t from, std::uint32_t to, std::uint32_t bytes) {
    std::vector<std::pair<std::uint32_t, OddPadEntry>> moved;
    for (auto it = g_odd.lower_bound(from); it != g_odd.end() && it->first < from + bytes; ++it)
        moved.emplace_back(it->first - from + to, it->second);
    odd_pad_clear(to, bytes);
    for (const auto& [at, e] : moved) g_odd[at] = e;
}

std::size_t odd_pad_count() { return g_odd.size(); }

OddPadTick& odd_pad_tick() { return g_tick; }

bool bup_side_read(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return true;  // no file: no odd entries
    std::vector<std::uint8_t> in;
    std::uint8_t buf[4096];
    for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) in.insert(in.end(), buf, buf + n);
    std::fclose(f);
    const std::size_t magic = sizeof kSideMagic - 1;
    if (in.size() < magic || !std::equal(in.begin(), in.begin() + std::ptrdiff_t(magic), kSideMagic)) return false;
    std::size_t at = magic;
    bool ok = true;
    const auto get = [&](int bytes) {
        std::uint64_t v = 0;
        if (at + std::size_t(bytes) > in.size()) return ok = false, v;
        for (int i = 0; i < bytes; ++i) v |= std::uint64_t(in[at + std::size_t(i)]) << (8 * i);
        at += std::size_t(bytes);
        return v;
    };
    std::map<std::string, SaveSide> loaded;
    while (ok && at < in.size()) {
        const std::size_t len = std::size_t(get(4));
        if (!ok || at + len > in.size()) {
            ok = false;
            break;
        }
        std::string key(in.begin() + std::ptrdiff_t(at), in.begin() + std::ptrdiff_t(at + len));
        at += len;
        SaveSide side;
        side.hash = get(8);
        const std::size_t n = std::size_t(get(4));
        for (std::size_t i = 0; ok && i < n; ++i) {
            const std::uint32_t offset = std::uint32_t(get(4));
            OddPadEntry e{};
            for (std::uint8_t& b : e) b = std::uint8_t(get(1));
            side.entries.emplace_back(offset, e);
        }
        if (ok) loaded[key] = std::move(side);
    }
    if (ok) g_save_side = std::move(loaded);
    return ok;
}

bool bup_side_write(const std::string& path, std::string& error) {
    namespace fs = std::filesystem;
    bool any = false;
    for (const auto& entry : g_save_side) any = any || !entry.second.entries.empty();
    std::error_code ec;
    if (!any) {  // no odd entries (every save made at 30): no file beside the save, and an old one goes
        fs::remove(path, ec);
        return true;
    }
    std::vector<std::uint8_t> out(kSideMagic, kSideMagic + sizeof kSideMagic - 1);
    const auto put = [&out](std::uint64_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) out.push_back(std::uint8_t(v >> (8 * i)));
    };
    for (const auto& [key, side] : g_save_side) {
        put(key.size(), 4);
        out.insert(out.end(), key.begin(), key.end());
        put(side.hash, 8);
        put(side.entries.size(), 4);
        for (const auto& [offset, e] : side.entries) {
            put(offset, 4);
            out.insert(out.end(), e.begin(), e.end());
        }
    }
    const std::string tmp = path + ".tmp";
    std::FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return error = "cannot write " + tmp, false;
    const bool wrote = std::fwrite(out.data(), 1, out.size(), f) == out.size();
    if (std::fclose(f) != 0 || !wrote) return error = "cannot write " + tmp, false;
    fs::rename(tmp, path, ec);  // (replaces the old file)
    if (ec) return error = "cannot rename " + tmp + ": " + ec.message(), false;
    return true;
}

// BIOS slot 0x358 (BUP_Init): called by the game as (library, work, &config) through the slot's pointer.
std::uint32_t bup_init_slot(std::uint32_t library, std::uint32_t work, std::uint32_t config, std::uint32_t) {
    bup_init(library, work, config);
    return 0;
}

}  // namespace spe::game
