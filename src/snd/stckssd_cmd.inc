// Members of Stckssd defined in stckssd_cmd.cpp (included inside the class in stckssd.h).

// Ax with byte 1 0x10-0x5F: songs and sequences (table 0x401C).
void start_sequence(std::uint32_t a3, std::uint32_t ch, std::uint8_t group);  // 0x1966
void start_song(std::uint32_t a2);         // 0x199C: track 0 from a song header (A2 = its byte 1)
std::uint32_t load_song_part(std::uint8_t part, std::uint32_t dest);  // 0x1A14: the SH-2 asked for a part; its length
void start_track(std::uint32_t a2, std::uint8_t head, std::uint16_t d0);  // 0x1A60: a sequence on tracks 1-7
void track_clear(std::uint32_t a4);        // 0x1ABA: a track record's 16 bytes cleared
void queued_song(std::uint32_t ch);        // 0x24C4 (A0 00 15): the song queued by 0x1A02 started for its channel

// Ax with byte 1 0x00-0x0F (the table at 0x1AD8; D0 = byte 2).
void control_command(std::uint32_t a3, std::uint32_t ch, std::uint8_t sub);  // 0x2164 (case 0: the table at 0x2174)
void tempo(std::uint8_t d0);               // 0x1AFA (case 0xE)
void level_command(std::uint8_t d0, std::uint32_t ch);  // 0x1B70 (case 1)
void level_apply(std::uint32_t d0);        // 0x1B86: the master level 0xEE9 into the channels and their voices' TL
std::uint32_t level_scale(std::uint32_t d0);  // 0x1BFA: a level scaled by 0xC2E (0xFFFFFFFF when it passes 0xFF)
void fade_in_start(std::uint8_t d0);       // 0x1B48 (case 4)
void fade_out_start(std::uint8_t d0);      // 0x1C16 (case 3)
void sample_set(std::uint32_t d0);         // 0x1C3A (case 5): a set of streamed samples loaded into sound RAM
void effect_coefficients(std::uint8_t d0, std::uint32_t ch);  // 0x1D10 (case 6)
bool effect_select(std::uint32_t& d0);     // 0x1D5E (case 8); false when the driver was reset
bool effect_load(std::uint32_t& d0);       // 0x1D76: the effect D0's DSP program and mixer 0
bool dsp_load(std::uint32_t a2, std::uint32_t& d0);  // 0x05F2: a packed DSP program into 0x700-0xBFF
bool mixer_change(std::uint32_t& d0);      // 0x1DE2 (case 0xB): the effect's mixer D0 into COEF/MADRS, then 0x1F4E
void mixer_sends(std::uint32_t& d0);       // 0x1F4E: the mixer's send list into the slots' EFSDL/EFPAN
bool mixer_record(std::uint32_t& a1);      // 0x1FCC: the selected effect's mixer record; false = tst.l (SP)+
void stream_command(std::uint8_t d0, std::uint32_t ch);  // 0x1FEE (case 0xC)
void effect_send(std::uint8_t d0, std::uint32_t ch);    // 0x2108 (case 9)
void effect_pan(std::uint8_t d0, std::uint32_t ch);     // 0x2148 (case 0xA)

// A0 00 xx (the table at 0x2174).
void tempo_up();                           // 0x21BC
void tempo_down();                         // 0x21DC
void transpose_all(std::uint8_t step);     // 0x220A / 0x2226
void stream_arm();                         // 0x222A
void streams_release();                    // 0x225C
void stop_all(std::uint32_t a3);           // 0x227E (and 0x2278, the transfer request)
void stop_song(std::uint32_t a3);          // 0x22FA
void stop_sequences(std::uint32_t a3);     // 0x2358
void voice_controls_reset(std::uint32_t a4);  // 0x239C: a voice's channel bend and its record's LFO cut
void note_sets_clear();                    // 0x23C2
void stereo();                             // 0x23DE
void mono();                               // 0x2400
void pause_toggle();                       // 0x2424

// Ax with byte 1 0x60-0xFF: the note sets (A6+0x380, the table at 0x403C).
void note_set_command(std::uint32_t a3, std::uint32_t ch, std::uint8_t byte1);  // 0x2938
void note_set_play(std::uint32_t a0, std::uint32_t a3);   // 0x2980
void note_set_voice(std::uint32_t a0, std::uint32_t a2, std::uint32_t a4, std::uint32_t slot, std::uint16_t d0);  // 0x2B4C
void note_set_off(std::uint32_t a0, std::uint32_t entry);  // 0x2BC8
void note_set_pan(std::uint32_t a0, std::uint8_t d0);      // 0x2C08
void note_set_input(std::uint32_t a0, std::uint8_t d0, std::uint8_t keep);  // 0x2C56
void note_set_select(std::uint32_t a0, std::uint8_t d0);   // 0x2C9C
void note_set_level(std::uint32_t a0, std::uint8_t d0);    // 0x2CD6
