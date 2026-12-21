#include "sat/memory.h"

#include <cstdio>
#include <cstdlib>

namespace spe::sat {

std::uint32_t Device::reg(std::uint32_t offset, int size) const {
    std::uint32_t v = 0;
    for (int i = 0; i < size; ++i) v = (v << 8) | (offset + i < regs_.size() ? regs_[offset + i] : 0);
    return v;
}

void Device::set_reg(std::uint32_t offset, int size, std::uint32_t value) {
    for (int i = size - 1; i >= 0; --i, value >>= 8)
        if (offset + i < regs_.size()) regs_[offset + i] = std::uint8_t(value);
}

std::uint32_t Device::read(std::uint32_t offset, int size) { return reg(offset, size); }
void Device::write(std::uint32_t offset, int size, std::uint32_t value) { set_reg(offset, size, value); }

Memory::Memory()
    : wram_h(kWramHSize), wram_l(kWramLSize), vdp1_vram(kVdp1VramSize), vdp1_fb(kVdp1FbSize),
      vdp2_vram(kVdp2VramSize), vdp2_cram(kVdp2CramSize), sound_ram(kSoundRamSize), backup(kBackupSize),
      port_stack(kPortStackSize) {
    // The port stack comes first: the WRAM-H mapping below must not claim its addresses.
    maps_.push_back({kPortStackBase, kPortStackSize, port_stack.data(), nullptr});
    // WRAM-H is mirrored through 0x06000000-0x07FFFFFF; the game only uses the first copy.
    maps_.push_back({kWramHBase, kWramHSize, wram_h.data(), nullptr});
    maps_.push_back({kWramLBase, kWramLSize, wram_l.data(), nullptr});
    maps_.push_back({kVdp1VramBase, kVdp1VramSize, vdp1_vram.data(), nullptr});
    maps_.push_back({kVdp1FbBase, kVdp1FbSize, vdp1_fb.data(), nullptr});
    maps_.push_back({kVdp2VramBase, kVdp2VramSize, vdp2_vram.data(), nullptr});
    maps_.push_back({kVdp2CramBase, kVdp2CramSize, vdp2_cram.data(), nullptr});
    maps_.push_back({kSoundRamBase, kSoundRamSize, sound_ram.data(), nullptr});
    maps_.push_back({kBackupBase, kBackupSize, backup.data(), nullptr});
    for (const Mapping& m : maps_)
        for (std::uint32_t off = 0; off < m.size; off += kPage) {
            const std::uint32_t page = (m.base + off) >> kPageBits;
            if (!pages_[page]) pages_[page] = m.plain + off;  // (the first mapping wins, as in find())
        }
}

void Memory::map_device(std::uint32_t base, std::unique_ptr<Device> dev) {
    maps_.push_back({base, std::uint32_t(dev->regs().size()), nullptr, dev.get()});
    devices_.push_back(std::move(dev));
}

Device* Memory::device_at(std::uint32_t phys) {
    const Mapping* m = find(physical(phys), 1);
    return m ? m->dev : nullptr;
}

const Memory::Mapping* Memory::find(std::uint32_t phys, std::uint32_t len) {
    for (const Mapping& m : maps_)
        if (phys >= m.base && phys - m.base + len <= m.size) return &m;
    return nullptr;
}

std::uint8_t* Memory::host(std::uint32_t a, std::uint32_t len) {
    const Mapping* m = find(physical(a), len);
    return m && m->plain ? m->plain + (physical(a) - m->base) : nullptr;
}

void Memory::fault(std::uint32_t a, int size, bool write) {
    faults.push_back({a, size, write});
    if (strict) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "unmapped %s of %d bytes at 0x%08X", write ? "write" : "read", size, a);
        fatal(buf);
    }
}

std::uint32_t Memory::io_read(std::uint32_t a, int size) {
    const std::uint32_t p = physical(a);
    if (const Mapping* m = find(p, std::uint32_t(size)); m && m->dev) return m->dev->read(p - m->base, size);
    fault(a, size, false);
    return 0;
}

void Memory::io_write(std::uint32_t a, int size, std::uint32_t v) {
    const std::uint32_t p = physical(a);
    if (const Mapping* m = find(p, std::uint32_t(size)); m && m->dev) return m->dev->write(p - m->base, size, v);
    fault(a, size, true);
}

std::uint8_t Memory::r8_mapped(std::uint32_t a) {
    if (std::uint8_t* h = host(a, 1)) return h[0];
    return std::uint8_t(io_read(a, 1));
}
std::uint16_t Memory::r16_mapped(std::uint32_t a) {
    if (std::uint8_t* h = host(a, 2)) return std::uint16_t((h[0] << 8) | h[1]);
    return std::uint16_t(io_read(a, 2));
}
std::uint32_t Memory::r32_mapped(std::uint32_t a) {
    if (std::uint8_t* h = host(a, 4))
        return (std::uint32_t(h[0]) << 24) | (std::uint32_t(h[1]) << 16) | (std::uint32_t(h[2]) << 8) | h[3];
    return io_read(a, 4);
}
void Memory::w8_mapped(std::uint32_t a, std::uint8_t v) {
    if (std::uint8_t* h = host(a, 1)) { h[0] = v; return; }
    io_write(a, 1, v);
}
void Memory::w16_mapped(std::uint32_t a, std::uint16_t v) {
    if (std::uint8_t* h = host(a, 2)) { h[0] = std::uint8_t(v >> 8); h[1] = std::uint8_t(v); return; }
    io_write(a, 2, v);
}
void Memory::w32_mapped(std::uint32_t a, std::uint32_t v) {
    if (std::uint8_t* h = host(a, 4)) {
        h[0] = std::uint8_t(v >> 24); h[1] = std::uint8_t(v >> 16); h[2] = std::uint8_t(v >> 8); h[3] = std::uint8_t(v);
        return;
    }
    io_write(a, 4, v);
}

}  // namespace spe::sat
