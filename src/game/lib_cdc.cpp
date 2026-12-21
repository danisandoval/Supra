// The SDK's CDC library linked into 0.BIN (docs/porting.md rule 8): its register accessors, kept as the library has
// them (the CD block at 0x25890000 is a register file in the port, src/sat/devices.cpp). The CD block commands
// themselves are stood in for as the boot reaches them (0.BIN's service table, D0002).
#include <algorithm>
#include <cstddef>

#include "game/functions.h"
#include "sat/machine.h"

namespace spe::game {

namespace {
constexpr std::uint32_t kHirq = 0x25890008, kHirqMask = 0x2589000c;
constexpr std::uint8_t kPeriodic = 0x20, kPause = 0x01, kPlay = 0x03;
constexpr std::uint32_t kTrackPosition = 2, kFadPosition = 1;

// Play and seek answer from the drive model in sat::Machine::cd (after Hornet's and Stratos's lib_cdc.cpp).
// The FAD a position record at `a` names (a longword type: 1 = frame address in the next longword, 2 = track and
// index bytes at +4 and +5, other = unchanged): a track's INDEX 01 (later indexes are not modelled), its end when
// `end` is set, or a frame address; `keep` for a type that leaves the position unchanged.
std::uint32_t position_fad(std::uint32_t a, bool end, std::uint32_t keep) {
  const sat::Machine::CdDrive& cd = sat::machine().cd;
  const std::uint32_t type = G<uint>(a);
  if (type == kTrackPosition) {
    const auto& t = cd.toc[G<byte>(a + 4) % cd.toc.size()];
    if (t.end == 0) return keep;  // no such track
    return end ? t.end : t.start;
  }
  if (type == kFadPosition) return G<uint>(a + 4) & 0xffffffu;
  return keep;
}

void seek_to(std::uint32_t a) {
  sat::Machine::CdDrive& cd = sat::machine().cd;
  cd.fad = position_fad(a, false, cd.fad);
  cd.track = cd.track_at(cd.fad);
  cd.index = 1;
  cd.sector_phase = 0;
}
}  // namespace

// 0x0600B8A0 (service +0xCC): CDC_GetCurStat, the drive's periodic status into `status` (Stratos's 0x06038A6A):
// status byte, repeat count +4, control/ADR +5 (track 1 is data, the rest CD-DA), track +6, index +7, FAD +8.
// Returns 0 (the SDK's -8, a report that is not periodic, never happens in the drive model).
int f_0600b8a0(Ptr<byte> status)
{
  const sat::Machine::CdDrive& cd = sat::machine().cd;
  const std::uint32_t a = status.addr;
  G<byte>(a) = byte(kPeriodic | cd.state);
  G<byte>(a + 4) = byte(cd.repeat);
  G<byte>(a + 5) = byte(cd.track == 1 ? 0x41 : 0x01);
  G<byte>(a + 6) = byte(cd.track);
  G<byte>(a + 7) = byte(cd.index);
  G<uint>(a + 8) = cd.fad & 0xffffffu;
  return 0;
}

// 0x0600BB94: CDC_CdPlay (CD block command 0x10): from the start position at `request` to the end position at +8
// (a track as an end means through that track), play mode at +0x10 (low nibble: repeats, 0x0F forever). The drive
// model starts at once; the host plays the CD-DA under its frame address.
void f_0600bb94(int request)
{
  sat::Machine::CdDrive& cd = sat::machine().cd;
  const std::uint32_t a = std::uint32_t(request);
  seek_to(a);
  cd.play_start = cd.fad;
  cd.play_end = position_fad(a + 8, true, cd.toc[cd.track].end != 0 ? cd.toc[cd.track].end : cd.fad + 1);
  cd.repeat = std::uint8_t(G<byte>(a + 0x10) & 0x0f);
  cd.state = kPlay;
}

// 0x0600BC32: CDC_CdSeek (command 0x11) to the position at `position`, pausing there (done at once).
void f_0600bc32(undefined4 position)
{
  seek_to(position);
  sat::machine().cd.state = kPause;
}

// 0x0600C450: the CD block's data transfer register's address.
undefined4 f_0600c450() { return 0x25818000; }

// 0x0600C456: HIRQ (the CD block's interrupt flags).
undefined2 f_0600c456() { return G<ushort>(kHirq); }

// 0x0600C45E: the HIRQ flags seen so far are gathered at 0x060179B0, then HIRQ is written (bits cleared) with bit 0
// (CMOK) kept.
void f_0600c45e(uint flags)
{
  G<ushort>(0x060179b0) = ushort(G<ushort>(0x060179b0) | G<ushort>(kHirq));
  f_0600c470(undefined2(flags | 1));
}

// 0x0600C470: HIRQ written.
void f_0600c470(undefined2 value) { G<ushort>(kHirq) = value; }

// 0x0600C49A: the HIRQ mask written.
void f_0600c49a(undefined2 mask) { G<ushort>(kHirqMask) = mask; }

// 0x0600C16C (service +0x130): CDC_SetSctLen, CD block command 0x60 (get length param_1, put length param_2). The
// CD block is not modelled: the command completes at once with 0 (CDC_ERR_OK) and raises ESEL (0x40), which the
// caller 0x0602016E then waits for through 0x0600F02E.
int f_0600c16c(byte, undefined1)
{
  G<ushort>(kHirq) = ushort(G<ushort>(kHirq) | 0x40);
  return 0;
}

// The sector buffer as spare RAM (Machine::CdDrive::partitions). After a won Championship 0x06020296 puts the game's
// data into a partition one 2340-byte sector at a time (0x060201D0: CDC_PutSctData, wait for the transfer, the words
// through the data port, CDC_DataEnd), and 0x0602042E reads it back (CDC_GetSctNum, CDC_GetSctData, the same wait,
// 2324 bytes a sector, CDC_DataEnd), then deletes it (CDC_DelSctData, waiting for EHST). Every command completes at
// once with 0 (CDC_ERR_OK), as decision 0001's devices do; the library's HIRQ writes are kept.

// 0x0600C220 (service +0x140): CDC_PutSctData, command 0x64: the data port takes `count` sectors for `partition`.
void f_0600c220(byte partition, undefined2)
{
  sat::Machine::CdDrive& cd = sat::machine().cd;
  cd.transfer = sat::Machine::CdDrive::Transfer::put;
  cd.transfer_partition = partition % cd.partitions.size();
  cd.transfer_words.clear();
  cd.transfer_pos = 0;
}

// 0x0600C196 (service +0x134): CDC_GetSctData, command 0x61: the data port gives sectors first .. first + count - 1
// of `partition`, each its user data (a put sector's words after its 3 header words).
void f_0600c196(byte partition, undefined2 first, undefined2 count)
{
  sat::Machine::CdDrive& cd = sat::machine().cd;
  cd.transfer = sat::Machine::CdDrive::Transfer::get;
  cd.transfer_partition = partition % cd.partitions.size();
  cd.transfer_words.clear();
  cd.transfer_pos = 0;
  const auto& sectors = cd.partitions[cd.transfer_partition];
  for (std::size_t s = std::uint16_t(first); s < sectors.size() && s < std::size_t(std::uint16_t(first)) + std::uint16_t(count); ++s) {
    for (std::size_t w = 0; w < sat::Machine::CdDrive::kUserWords; ++w) {
      const std::size_t i = sat::Machine::CdDrive::kHeaderWords + w;
      cd.transfer_words.push_back(i < sectors[s].size() ? sectors[s][i] : 0);
    }
  }
}

// 0x0600C1C4 (service +0x138): CDC_DelSctData, command 0x62: sectors first .. first + count - 1 of `partition` are
// freed; EHST (0x80) is raised, which the caller 0x060203B4 waits for through 0x0600F02E.
void f_0600c1c4(byte partition, undefined2 first, undefined2 count)
{
  auto& sectors = sat::machine().cd.partitions[partition % 24];
  const std::size_t from = std::min<std::size_t>(std::uint16_t(first), sectors.size());
  const std::size_t to = std::min<std::size_t>(from + std::uint16_t(count), sectors.size());
  sectors.erase(sectors.begin() + std::ptrdiff_t(from), sectors.begin() + std::ptrdiff_t(to));
  G<ushort>(kHirq) = ushort(G<ushort>(kHirq) | 0x80);
}

// 0x0600BFB6 (service +0x118): CDC_GetSctNum, command 0x51: the sector count of `partition` into `count`.
undefined4 f_0600bfb6(byte partition, Ptr<uint> count)
{
  *count = uint(sat::machine().cd.partitions[partition % 24].size());
  return 0;
}

// 0x0600BAF4 (service +0xC4): wait for the data transfer to be ready (put when `put` is 1). Always ready: 0. The
// library then clears DRDY (it writes HIRQ with 0xFFFD; on the CD block a HIRQ write clears the bits written as 0,
// which the port's register file f_0600C470 does not model, so the bit is cleared here directly).
int f_0600baf4(int)
{
  G<ushort>(kHirq) = ushort(G<ushort>(kHirq) & 0xfffd);
  return 0;
}

// 0x0600BB3E (service +0xC8): CDC_DataEnd, command 0x06: the transfer ends and `words` gets the longwords moved. A
// put's words become the partition's new sectors (2340 bytes each).
undefined4 f_0600bb3e(Ptr<uint> words)
{
  sat::Machine::CdDrive& cd = sat::machine().cd;
  using Cd = sat::Machine::CdDrive;
  std::size_t moved = 0;
  if (cd.transfer == Cd::Transfer::put) {
    moved = cd.transfer_words.size();
    for (std::size_t at = 0; at < cd.transfer_words.size(); at += Cd::kPutWords) {
      const std::size_t end = std::min(at + Cd::kPutWords, cd.transfer_words.size());
      cd.partitions[cd.transfer_partition].emplace_back(cd.transfer_words.begin() + std::ptrdiff_t(at),
                                                        cd.transfer_words.begin() + std::ptrdiff_t(end));
    }
  } else if (cd.transfer == Cd::Transfer::get) {
    moved = cd.transfer_pos;
  }
  cd.transfer = Cd::Transfer::none;
  cd.transfer_words.clear();
  cd.transfer_pos = 0;
  *words = uint(moved) & 0xffffffu;
  G<ushort>(kHirq) = ushort(G<ushort>(kHirq) & 0xfffd);  // DRDY cleared, as f_0600baf4
  return 0;
}

}  // namespace spe::game
