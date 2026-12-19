// The order a song's rows play in, as the OS's song walker (MainOS 0x23D998), and from it the song's timing: each row's
// length, when it is first reached, how long the song runs.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
#include "MdDump.h"
#include "MdSequencer.h"

namespace mnm::md {

struct SongCursor { int row = 0; std::array<int16_t, 256> loops{}; };   // the next row; each LOOP row's jumps so far

// The next pattern row to play (the cursor moves past it), -1 when the song ends: END, the rows running out, or a LOOP
// onto itself (HALT). A LOOP jumps to its target as often as it says (0 = forever); other row types are skipped.
inline int songNextRow(const mddump::Song& s, SongCursor& cur)
{
    for (int guard = 0; guard < 4096; ++guard) {
        if (cur.row < 0 || cur.row >= int(s.rows.size()) || cur.row >= 256) return -1;
        const auto* r = s.rows[size_t(cur.row)].bytes;
        if (r[0] == 0xFF) return -1;
        if (r[0] == 0xFE) {
            if (r[3] == cur.row) return -1;
            auto& n = cur.loops[size_t(cur.row)];
            if (r[2] == 0) cur.row = r[3];
            else if (n < r[2]) { ++n; cur.row = r[3]; }
            else { n = 0; ++cur.row; }
            continue;
        }
        const int row = cur.row++;
        if (r[0] < 128) return row;
    }
    return -1;
}

// One pass of a pattern row in clocks (24 a quarter note); p null: an empty slot, 16 steps at 1x. As PatternPlayer.
inline int songPassClocks(const mddump::SongRow& r, const mddump::Pattern* p)
{
    const int len = p ? std::clamp(int(p->length), 1, p->extended ? 64 : 32) : 16;
    const int start = std::clamp(int(r.bytes[8]), 0, len - 1);
    const int end = r.bytes[9] <= start || r.bytes[9] > len ? len : r.bytes[9];
    return (end - start) * PatternPlayer::stepClocks(p ? p->doubleTempo : 0);
}

struct SongTiming {
    struct Row { double clocks = 0, at = -1, atSeconds = -1; };   // its length (repeats counted); when it first plays (-1: never)
    std::vector<Row> rows;
    double clocks = 0, seconds = 0;   // the whole song
    bool endless = false;             // it loops forever (clocks / seconds mean nothing then)
};

// passClocks: songPassClocks of each row (0 for LOOP / END). rowTempos: the rows' tempos count, else bpm throughout.
inline SongTiming songTiming(const mddump::Song& s, const std::vector<int>& passClocks, double bpm, bool rowTempos)
{
    SongTiming t;
    t.rows.resize(s.rows.size());
    for (size_t i = 0; i < s.rows.size(); ++i) t.rows[i].clocks = double(passClocks[i]) * (int(s.rows[i].bytes[2]) + 1);
    SongCursor cur, mark;
    for (int n = 0, next = 64;; ++n) {
        const int row = songNextRow(s, cur);
        if (row < 0) return t;
        auto& r = t.rows[size_t(row)];
        const auto* b = s.rows[size_t(row)].bytes;
        if (const int tempo = (b[6] << 8) | b[7]; rowTempos && tempo != 0xFFFF && tempo >= 30 * 24) bpm = std::clamp(tempo / 24.0, 30.0, 300.0);
        if (r.at < 0) { r.at = t.clocks; r.atSeconds = t.seconds; }
        t.clocks += r.clocks;
        t.seconds += r.clocks / 24.0 * 60.0 / bpm;
        if ((n > 0 && cur.row == mark.row && cur.loops == mark.loops) || n >= 50000) { t.endless = true; return t; }   // where it was before
        if (n == 0 || n == next) { mark = cur; if (n) next *= 2; }
    }
}

} // namespace mnm::md
