#include "sat/snapshot.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace spe::sat {

namespace {

std::vector<StatePart>& parts() {
    static std::vector<StatePart> p;
    return p;
}

std::array<std::vector<std::uint8_t>*, 9> images(Memory& mem) {
    return {&mem.wram_h,    &mem.wram_l,    &mem.vdp1_vram, &mem.vdp1_fb,   &mem.vdp2_vram,
            &mem.vdp2_cram, &mem.sound_ram, &mem.backup,    &mem.port_stack};
}

// Copies into the existing buffer: the memory map holds pointers to the images' storage.
void copy_into(std::vector<std::uint8_t>& dst, const std::vector<std::uint8_t>& src) {
    if (dst.size() != src.size()) fatal("snapshot: image size changed");
    std::memcpy(dst.data(), src.data(), src.size());
}

Vdp1Device* vdp1(Memory& mem) { return dynamic_cast<Vdp1Device*>(mem.device_at(0x05D00000)); }

}  // namespace

void add_state_part(StatePart part) {
    for (StatePart& p : parts())
        if (std::string(p.name) == part.name) {
            p = std::move(part);
            return;
        }
    parts().push_back(std::move(part));
}

Snapshot save_snapshot(Machine& m) {
    Snapshot s;
    for (auto* image : images(m.mem)) s.images.push_back(*image);
    for (const auto& dev : m.mem.devices()) s.regs.push_back(dev->regs());
    if (auto* v = vdp1(m.mem)) s.vdp1 = v->state();
    s.faults = m.mem.faults;
    s.vectors = m.vectors;
    s.scu_mask = m.scu_mask;
    s.field = m.field;
    s.pad = m.pad;
    s.pad_connected = m.pad_connected;
    s.cd = m.cd;
    s.sound.emplace(m.sound);
    s.sound_phase = m.sound_phase;
    s.port_sp = m.port_sp;
    s.frame_point = m.frame_point;
    s.rate_one_field = m.rate.one_field;
    s.rate_sub = m.rate.sub;
    s.rate_contacts = m.rate.contacts;
    s.round_transition = m.round_transition;
    for (const StatePart& p : parts()) s.parts.push_back(p.save());
    return s;
}

void load_snapshot(Machine& m, const Snapshot& s) {
    const auto dst = images(m.mem);
    for (std::size_t i = 0; i < dst.size(); ++i) copy_into(*dst[i], s.images[i]);
    const auto& devs = m.mem.devices();
    for (std::size_t i = 0; i < devs.size(); ++i) copy_into(devs[i]->regs(), s.regs[i]);
    if (auto* v = vdp1(m.mem)) v->set_state(s.vdp1);
    m.mem.faults = s.faults;
    m.vectors = s.vectors;
    m.scu_mask = s.scu_mask;
    m.field = s.field;
    m.pad = s.pad;
    m.pad_connected = s.pad_connected;
    m.cd = s.cd;
    m.sound = *s.sound;
    m.sound_phase = s.sound_phase;
    m.port_sp = s.port_sp;
    m.frame_point = s.frame_point;
    m.rate.one_field = s.rate_one_field;
    m.rate.sub = s.rate_sub;
    m.rate.contacts = s.rate_contacts;
    m.round_transition = s.round_transition;
    for (std::size_t i = 0; i < parts().size() && i < s.parts.size(); ++i) parts()[i].load(s.parts[i].get());
}

}  // namespace spe::sat
