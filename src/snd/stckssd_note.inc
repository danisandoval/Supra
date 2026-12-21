// Members of Stckssd defined in stckssd_note.cpp (included inside the class in stckssd.h).

// 0x135A's results the key-on path goes on with: D5.w, the byte offset into the pitch tables at 0x280 and 0x100
// (0..0x17E for a pitch inside the octave), and D6.w, the octave carry (0, 0x0800 or 0xF800).
struct PitchResult {
    std::uint16_t index;
    std::uint16_t carry;
};

// The key-on path returns false only when a zero divide reset the driver (0x0F4A; vector 5 = 0x882): the event ends.
bool key_on_channel(std::uint32_t a0, std::uint32_t a3, std::uint32_t ch);  // 0x0B2C: a note on for channel record A0
bool find_sample(std::uint16_t number);   // 0x0CE6: the sample header for a sample number; false = tst.l (SP)+
bool key_on_voice(std::uint32_t a0, std::uint32_t a2, std::uint32_t a4, std::uint32_t ch);  // 0x0D7A
// 0x0F4A: the sample header A2 into the voice A4's slot D4 with the rate D2.w, then the key on (also called from
// 0x2B28, outside).
bool start_sample(std::uint32_t a0, std::uint32_t a2, std::uint32_t a4, std::uint32_t slot, std::uint16_t rate);
void voice_pan(std::uint32_t slot, std::uint8_t d0);  // 0x113C: DISDL/DIPAN of the slot (0xEDD in mono)
bool allocate_voice(std::uint32_t& a4);   // 0x1156: a free voice record (also called from 0x2A74); false = abort
bool steal_voice(std::uint32_t& a4);      // 0x11A8: the oldest voice released for reuse; false = abort
void note_off_key(std::uint32_t a0, std::uint16_t key, std::uint32_t ch);  // 0x1234: key off the voices of a key
void release_note(std::uint32_t a0, std::uint32_t a4);   // 0x126E: key off one voice (or hold it for the pedal)
void bend_voice(std::uint32_t a4);        // 0x1352: the channel's bend 0xED4 into a voice's pitch
PitchResult set_pitch(std::uint32_t a4, std::uint16_t bend, std::uint8_t key);  // 0x135A: OCT/FNS of a voice
void channel_lfo(std::uint32_t a0);       // 0x1648: the channel record's LFO word into its voices' slots
static std::uint8_t pan_code(std::uint8_t d0);  // 0x176A: a MIDI pan 0-0x7F as DIPAN (also called from 0x215A, 0x2C0A)
