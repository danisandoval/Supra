// Byte-exact images of the Saturn memories the game uses, addressed by Saturn address (docs/decisions/0001).
// Values are big-endian in the images, as on the Saturn, so a dump compares directly with the oracle's domains.
// I/O register ranges are Devices: plain register files by default, with behaviour where the game needs it.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace spe::sat {

// Sizes and bases (physical addresses: bits 27..0; the cache-through mirrors 0x2xxxxxxx map to the same place).
inline constexpr std::uint32_t kWramHBase = 0x06000000, kWramHSize = 0x100000;
inline constexpr std::uint32_t kWramLBase = 0x00200000, kWramLSize = 0x100000;
inline constexpr std::uint32_t kVdp1VramBase = 0x05C00000, kVdp1VramSize = 0x80000;
inline constexpr std::uint32_t kVdp1FbBase = 0x05C80000, kVdp1FbSize = 0x40000;
inline constexpr std::uint32_t kVdp2VramBase = 0x05E00000, kVdp2VramSize = 0x80000;
inline constexpr std::uint32_t kVdp2CramBase = 0x05F00000, kVdp2CramSize = 0x1000;
inline constexpr std::uint32_t kSoundRamBase = 0x05A00000, kSoundRamSize = 0x80000;
inline constexpr std::uint32_t kBackupBase = 0x00180000, kBackupSize = 0x10000;
// The port's own stack for locals the game addresses (src/game/port.h SatStack): an address the Saturn leaves
// unused (inside the WRAM-H mirror range, which the game never addresses), so it is in no compared image.
inline constexpr std::uint32_t kPortStackBase = 0x07F00000, kPortStackSize = 0x40000;

// A memory-mapped I/O range. Offsets are from the range's base; size is 1, 2 or 4; values are as the CPU sees
// them (big-endian assembly is the device's business).
class Device {
public:
    explicit Device(std::string name, std::uint32_t size) : name_(std::move(name)), regs_(size) {}
    virtual ~Device() = default;
    virtual std::uint32_t read(std::uint32_t offset, int size);
    virtual void write(std::uint32_t offset, int size, std::uint32_t value);
    const std::string& name() const { return name_; }
    std::vector<std::uint8_t>& regs() { return regs_; }
    std::uint32_t reg(std::uint32_t offset, int size) const;  // big-endian read of the register file
    void set_reg(std::uint32_t offset, int size, std::uint32_t value);

private:
    std::string name_;
    std::vector<std::uint8_t> regs_;
};

struct MemoryFault {
    std::uint32_t address;
    int size;
    bool write;
};

class Memory {
public:
    Memory();
    Memory(const Memory&) = delete;  // (its mappings and pages point into its own images)
    Memory& operator=(const Memory&) = delete;

    // Big-endian accesses. Plain memory (work RAM, VRAM, sound RAM...: nearly every access the game makes) is reached
    // inline through a page table; devices and the rest through the mapping list (the same bytes either way).
    std::uint8_t r8(std::uint32_t a) {
        if (const std::uint8_t* h = wram(a, 1)) return h[0];
        return r8_mapped(a);
    }
    std::uint16_t r16(std::uint32_t a) {
        if (const std::uint8_t* h = wram(a, 2)) return std::uint16_t((h[0] << 8) | h[1]);
        return r16_mapped(a);
    }
    std::uint32_t r32(std::uint32_t a) {
        if (const std::uint8_t* h = wram(a, 4))
            return (std::uint32_t(h[0]) << 24) | (std::uint32_t(h[1]) << 16) | (std::uint32_t(h[2]) << 8) | h[3];
        return r32_mapped(a);
    }
    void w8(std::uint32_t a, std::uint8_t v) {
        if (on_watch_write) [[unlikely]] watch_write(a, 1, v);
        if (std::uint8_t* h = wram(a, 1)) h[0] = v;
        else w8_mapped(a, v);
    }
    void w16(std::uint32_t a, std::uint16_t v) {
        if (on_watch_write) [[unlikely]] watch_write(a, 2, v);
        if (std::uint8_t* h = wram(a, 2)) h[0] = std::uint8_t(v >> 8), h[1] = std::uint8_t(v);
        else w16_mapped(a, v);
    }
    void w32(std::uint32_t a, std::uint32_t v) {
        if (on_watch_write) [[unlikely]] watch_write(a, 4, v);
        if (std::uint8_t* h = wram(a, 4))
            h[0] = std::uint8_t(v >> 24), h[1] = std::uint8_t(v >> 16), h[2] = std::uint8_t(v >> 8), h[3] = std::uint8_t(v);
        else w32_mapped(a, v);
    }

    // Host pointer to `len` bytes of plain memory at `a` (RAM/VRAM images), or null for I/O or unmapped.
    std::uint8_t* host(std::uint32_t a, std::uint32_t len);

    // Installs the device for [base, base+size) (physical address).
    void map_device(std::uint32_t base, std::unique_ptr<Device> dev);
    Device* device_at(std::uint32_t physical);
    const std::vector<std::unique_ptr<Device>>& devices() const { return devices_; }  // in mapping order

    std::vector<std::uint8_t> wram_h, wram_l, vdp1_vram, vdp1_fb, vdp2_vram, vdp2_cram, sound_ram, backup, port_stack;

    // Debug (run --watch-write): a write through w8/w16/w32 that touches the physical range [watch_lo, watch_hi] calls
    // on_watch_write before it lands. Writes through host() pointers (block copies) are not seen.
    std::uint32_t watch_lo = 0, watch_hi = 0;
    void (*on_watch_write)(std::uint32_t a, int size, std::uint32_t v) = nullptr;
    void watch_write(std::uint32_t a, int size, std::uint32_t v) {
        const std::uint32_t p = physical(a);
        if (p <= watch_hi && p + std::uint32_t(size) > watch_lo) on_watch_write(a, size, v);
    }

    // Unmapped accesses are recorded (and stop the run in strict mode, the default for ported code under test).
    std::vector<MemoryFault> faults;
    bool strict = true;

    static constexpr std::uint32_t physical(std::uint32_t a) {
        // Areas 0x0 (cached) and 0x2 (cache-through) are the same 27-bit bus; others (on-chip 0xFFFFxxxx) are kept.
        const std::uint32_t area = a >> 29;
        return (area == 0 || area == 1) ? (a & 0x07FFFFFF) : a;
    }

private:
    struct Mapping {
        std::uint32_t base, size;
        std::uint8_t* plain;  // RAM image, or null for a device
        Device* dev;
    };
    const Mapping* find(std::uint32_t phys, std::uint32_t len);
    // `len` bytes at `a` in plain memory (a RAM or VRAM image), through the page table, or null (a device, unmapped,
    // on-chip, or an access across a page's end: the mapping list decides those).
    std::uint8_t* wram(std::uint32_t a, std::uint32_t len) {
        const std::uint32_t p = physical(a);
        if (p >= kPagedSpan || (p & (kPage - 1)) + len > kPage) return nullptr;
        std::uint8_t* const page = pages_[p >> kPageBits];
        return page ? page + (p & (kPage - 1)) : nullptr;
    }
    // The plain mappings by 4 KiB page of the 27-bit bus (every plain mapping is page-aligned; the first mapping that
    // holds a page wins, as find() decides).
    static constexpr std::uint32_t kPageBits = 12, kPage = 1u << kPageBits, kPagedSpan = 0x08000000;
    std::vector<std::uint8_t*> pages_ = std::vector<std::uint8_t*>(kPagedSpan >> kPageBits, nullptr);
    std::uint8_t r8_mapped(std::uint32_t a);
    std::uint16_t r16_mapped(std::uint32_t a);
    std::uint32_t r32_mapped(std::uint32_t a);
    void w8_mapped(std::uint32_t a, std::uint8_t v);
    void w16_mapped(std::uint32_t a, std::uint16_t v);
    void w32_mapped(std::uint32_t a, std::uint32_t v);
    std::uint32_t io_read(std::uint32_t a, int size);
    void io_write(std::uint32_t a, int size, std::uint32_t v);
    void fault(std::uint32_t a, int size, bool write);

    std::vector<Mapping> maps_;
    std::vector<std::unique_ptr<Device>> devices_;
};

[[noreturn]] void fatal(const std::string& message);  // logs, writes the crash report, exits

// Thrown by fatal() instead while fatal_throws is set (a search that drops the branch and goes on: sat/snapshot.h).
struct FatalError {
    std::string message;
};
inline bool fatal_throws = false;

}  // namespace spe::sat
