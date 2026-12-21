#include "sat/devices.h"

#include "sat/bios.h"
#include "sat/machine.h"
#include "sat/scu.h"

namespace spe::sat {

namespace {

// The BIOS ROM's exception vector table, read-only (sat/bios.h bios_rom_vector says what it holds and why).
class BiosVectorDevice final : public Device {
public:
    BiosVectorDevice() : Device("BIOS vectors", 0x400) {
        for (std::uint32_t i = 0; i < 0x100; ++i) set_reg(i * 4, 4, bios_rom_vector(i));
    }
    void write(std::uint32_t, int, std::uint32_t) override {}
};

// The CD block's data transfer register 0x25818000: longwords to and from the sector buffer (Machine::CdDrive, the
// transfers src/game/lib_cdc.cpp starts).
class CdDataDevice final : public Device {
public:
    CdDataDevice() : Device("CD data port", 4) {}
    std::uint32_t read(std::uint32_t, int) override { return machine().cd.data_read(); }
    void write(std::uint32_t, int, std::uint32_t value) override { machine().cd.data_write(value); }
};

// SMPC: a command written to COMREG completes at once (decision 0001: devices finish immediately). The busy flag
// SF clears, OREG31 echoes the command and SR says no more data. SNDON / SNDOFF start and stop the native sound
// driver; the slave SH-2 switches have no effect.
//
// INTBACK (0x10) is modelled for a game whose peripheral library is its own code (Touring Car's 0.BIN, 0x0600F5FE;
// Stratos and Hornet stand in for theirs, which never reach this): the command stays busy and its result comes in
// phases, each delivered with the SMPC interrupt (SCU vector 0x47) by smpc_service() at the next vblank-out, the
// point where the port samples the pads: the status (IREG0 bit 0) with the clock, then, when IREG1's PEN bit (0x08)
// asks for them, the two ports' peripheral data once the handler toggles IREG0 bit 7 (continue). Any other IREG0
// write while it waits ends the command, as does the last phase. Values not read from the machine are the oracle's
// (BizHawk 2.11.1, USA Saturn, no cartridge; Supra local/oracle/gate0, frame 980: the library's copies at
// 0x06017A54-0x06017A5F and 0x06017AA0).
//   status: OREG0 0x80 (clock set), OREG1-7 year (2 bytes), weekday << 4 | month, day, hour, minute, second (BCD),
//     OREG8 cartridge 0, OREG9 area 4 (North America), OREG10-11 system status 0x2F 0x42, OREG12-15 SMEM 0; SR 0x40,
//     with 0x20 when peripheral data follows;
//   peripheral data: per port 0xF1 (direct connection, one peripheral), id 0x02 (standard pad, 2 bytes), the two
//     data bytes active low (the low three bits of the second always set); SR 0xC0 (first data, none left).
// The clock starts at the oracle's pinned date (2026-12-15 00:00:00, a Tuesday, BizHawk's RTC with real time off,
// tools/oracle/bizhawk_sync.ps1) at power-on and counts NTSC fields; port field 0 is the first program's entry,
// kBootFrames oracle frames after power-on.
class SmpcDevice final : public Device {
public:
    SmpcDevice() : Device("SMPC", 0x80) {}
    // A read of SF while an INTBACK phase is ready delivers it then: code that polls SF between fields (Touring
    // Car's SSHOFF at 0x060D302E, right after the vblank-out handler's INTBACK) finds the command done, as the SMPC
    // finishes it within the field.
    std::uint32_t read(std::uint32_t offset, int size) override {
        if (offset <= kSf && offset + std::uint32_t(size) > kSf &&
            (phase_ == Phase::status || phase_ == Phase::peripherals))
            service(machine());
        return Device::read(offset, size);
    }
    void write(std::uint32_t offset, int size, std::uint32_t value) override {
        Device::write(offset, size, value);
        const std::uint32_t last = offset + std::uint32_t(size) - 1;
        if (last == kIreg0 && phase_ != Phase::idle) {
            const std::uint8_t ireg0 = std::uint8_t(reg(kIreg0, 1));
            if (phase_ == Phase::wait_continue && ((ireg0 ^ last_ireg0_) & 0x80)) phase_ = Phase::peripherals;
            else end_intback();
            last_ireg0_ = ireg0;
        }
        if (last == kComreg) {
            const std::uint8_t command = std::uint8_t(value);
            set_reg(kOreg31, 1, command);
            if (command == kIntback) {
                const std::uint8_t ireg0 = std::uint8_t(reg(kIreg0, 1)), ireg1 = std::uint8_t(reg(kIreg1, 1));
                last_ireg0_ = ireg0;
                want_peripherals_ = (ireg1 & 0x08) != 0;
                phase_ = (ireg0 & 1) ? Phase::status : want_peripherals_ ? Phase::peripherals : Phase::idle;
                if (phase_ == Phase::idle) set_reg(kSf, 1, 0);  // (nothing asked for)
            } else {
                set_reg(kSr, 1, 0x40);
                set_reg(kSf, 1, 0);
            }
            if (command == kSndOn) machine().sound.start();
            if (command == kSndOff) machine().sound.stop();
            ++commands;
        }
    }

    // Runs the INTBACK phases that are ready, each with the SMPC interrupt (vector 0x47) unless the SCU masks it.
    void service(Machine& m) {
        for (int guard = 0; guard < 4 && (phase_ == Phase::status || phase_ == Phase::peripherals); ++guard) {
            if (m.scu_mask & kScuMaskSmpc) return;
            if (phase_ == Phase::status) {
                write_status(m);
                phase_ = want_peripherals_ ? Phase::wait_continue : Phase::done;
            } else {
                write_peripherals(m);
                phase_ = Phase::done;
            }
            // The phase's data is out: SF clears (also while the command waits for continue or break, so that a
            // command issued meanwhile, Touring Car's SSHOFF at 0x060D302E, finds the SMPC free).
            set_reg(kSf, 1, 0);
            if (m.vectors[kVecSmpc]) m.call(m.vectors[kVecSmpc], 0, 0, 0, 0);
            if (phase_ == Phase::done) end_intback();
        }
    }
    std::uint64_t commands = 0;

private:
    enum class Phase { idle, status, wait_continue, peripherals, done };
    static constexpr std::uint32_t kIreg0 = 0x01, kIreg1 = 0x03, kComreg = 0x1f, kOreg0 = 0x21, kOreg31 = 0x5f,
                                   kSr = 0x61, kSf = 0x63;
    static constexpr std::uint8_t kSndOn = 0x06, kSndOff = 0x07, kIntback = 0x10;
    static constexpr std::uint32_t kScuMaskSmpc = 0x80;
    static constexpr int kVecSmpc = 0x47;
    // Oracle frames from power-on to the first program's entry: the oracle reaches scene 0 step 1 (0x06006204 = 1,
    // 0x0606D01C) at frame 980 and the port at field 27 (run race5 against the port's scenes.tsv, 2026-12-16).
    static constexpr std::uint64_t kBootFrames = 953;

    void oreg(int n, std::uint8_t v) { set_reg(kOreg0 + 2 * std::uint32_t(n), 1, v); }
    static std::uint8_t bcd(unsigned v) { return std::uint8_t((v / 10) << 4 | (v % 10)); }

    void write_status(const Machine& m) {
        const std::uint64_t seconds = (m.field + kBootFrames) * 1001 / 60000;
        const unsigned days = unsigned(seconds / 86400);  // (runs never pass the end of December)
        oreg(0, 0x80);
        oreg(1, 0x20);
        oreg(2, 0x26);
        oreg(3, std::uint8_t(((2 + days) % 7) << 4 | 12));
        oreg(4, bcd(15 + days));
        oreg(5, bcd(unsigned(seconds / 3600 % 24)));
        oreg(6, bcd(unsigned(seconds / 60 % 60)));
        oreg(7, bcd(unsigned(seconds % 60)));
        oreg(8, 0x00);
        oreg(9, 0x04);
        oreg(10, 0x2f);
        oreg(11, 0x42);
        for (int i = 12; i < 16; ++i) oreg(i, 0);
        set_reg(kSr, 1, want_peripherals_ ? 0x60 : 0x40);
    }

    void write_peripherals(const Machine& m) {
        int n = 0;
        for (std::size_t port = 0; port < 2; ++port) {
            if (!m.pad_connected[port]) {
                oreg(n++, 0xf0);  // direct connection, nothing on it
                continue;
            }
            const std::uint16_t data = std::uint16_t(~m.pad[port] | 0x0007);
            oreg(n++, 0xf1);
            oreg(n++, 0x02);
            oreg(n++, std::uint8_t(data >> 8));
            oreg(n++, std::uint8_t(data));
        }
        set_reg(kSr, 1, 0xc0);
    }

    void end_intback() {
        phase_ = Phase::idle;
        set_reg(kSf, 1, 0);
    }

    Phase phase_ = Phase::idle;
    bool want_peripherals_ = false;
    std::uint8_t last_ireg0_ = 0;
};

}  // namespace

void Vdp1Device::write(std::uint32_t offset, int size, std::uint32_t value) {
    Device::write(offset, size, value);
    const std::uint32_t last = offset + std::uint32_t(size) - 1;
    if (offset <= kFbcr + 1 && last >= kFbcr && (reg(kFbcr, 2) & 3) == 3) change_requested_ = true;
    if (offset <= kPtmr + 1 && last >= kPtmr && (reg(kPtmr, 2) & 3) == 1) draw();
}

void Vdp1Device::vblank() {
    // FBCR's FCM bit clear: automatic frame change at every field (the menus run so; 0x06005502).
    const bool automatic = (reg(kFbcr, 2) & 2) == 0;
    if (!change_requested_ && !automatic) return;
    change_requested_ = false;
    ++changes;
    std::swap(shown_, drawn_);
    if ((reg(kPtmr, 2) & 3) == 2) draw();
}

void Vdp1Device::draw() {
    drawn_.vram = mem_.vdp1_vram;
    drawn_.erase_word = std::uint16_t(reg(kEwdr, 2));
    draw_end_pending_ = true;
}

void smpc_service(Machine& m) {
    if (auto* smpc = dynamic_cast<SmpcDevice*>(m.mem.device_at(0x00100000))) smpc->service(m);
}

void map_default_devices(Memory& mem) {
    // Register files of the hardware the game touches (docs/decisions/0001). Behaviour is added where the game
    // needs it; until then a register reads back what was written.
    mem.map_device(0x00000000, std::make_unique<BiosVectorDevice>());
    mem.map_device(0x00100000, std::make_unique<SmpcDevice>());
    mem.map_device(0x01000000, std::make_unique<Device>("MINIT", 4));
    mem.map_device(0x01800000, std::make_unique<Device>("SINIT", 4));
    mem.map_device(0x05818000, std::make_unique<CdDataDevice>());
    mem.map_device(0x05890000, std::make_unique<Device>("CD block", 0x40));
    mem.map_device(0x05898000, std::make_unique<Device>("CD data", 4));
    mem.map_device(0x05B00000, std::make_unique<Device>("SCSP", 0x1000));
    mem.map_device(0x05D00000, std::make_unique<Vdp1Device>(mem));
    mem.map_device(0x05F80000, std::make_unique<Device>("VDP2 regs", 0x120));
    mem.map_device(0x05FE0000, std::make_unique<ScuDevice>(mem));
    mem.map_device(0xFFFFFE00, std::make_unique<Device>("SH-2 on-chip", 0x200));
}

}  // namespace spe::sat
