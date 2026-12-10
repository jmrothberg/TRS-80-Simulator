// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stddef.h>
#include <stdint.h>

// This MicroPython port uses byte strings. Each byte already owns one of the
// BASIC screen's 64 x 16 cells, including bytes in a UTF-8 comment on the SD.
template<class Draw>
void draw_console_cells(const char *text, size_t length, Draw draw) {
    const size_t limit = length < 1024 ? length : 1024;
    size_t pos = 0;
    while (pos < limit) {
        const size_t cell = pos;
        unsigned glyph = static_cast<uint8_t>(text[pos++]);
        if (glyph >= 0xc2 && glyph <= 0xf4) {
            const size_t tail = glyph < 0xe0 ? 1 : glyph < 0xf0 ? 2 : 3;
            unsigned code = glyph & (0x7f >> (tail + 1));
            size_t end = pos;
            while (end < limit && end - pos < tail) {
                const auto byte = static_cast<uint8_t>(text[end]);
                if ((byte & 0xc0) != 0x80) break;
                code = (code << 6) | (byte & 0x3f);
                ++end;
            }
            if (end - pos == tail) {
                pos = end;
                glyph = code;
            }
        }
        if (glyph == 0x2013 || glyph == 0x2014) glyph = '-';
        draw(cell, glyph);
    }
}
