// A UTF-8 comment on a retained LIST page must not shift later text or the prompt.
#include "src/console_cells.h"
#include <array>
#include <cassert>
#include <cstring>

int main() {
    std::array<char,1024> text;
    text.fill(' ');
    std::memcpy(text.data(), "10 REM A—B", sizeof("10 REM A—B")-1);
    std::memcpy(text.data()+64, "20 REM C", 8);
    std::memcpy(text.data()+126, "→", 3); // wraps across the row boundary
    text[192] = static_cast<char>(0xbf); // raw TRS-80 semigraphic
    text[193] = static_cast<char>(0xa0);
    std::memcpy(text.data()+256, "BREAK", 5);
    text[960] = '>';
    text[1023] = static_cast<char>(0xe2); // truncated sequence at the last cell

    std::array<unsigned,1024> cells{};
    draw_console_cells(text.data(),text.size(),[&](size_t cell,unsigned glyph) {
        cells.at(cell) = glyph;
    });
    assert(cells[8]=='-' && cells[9]==0 && cells[10]==0 && cells[11]=='B');
    assert(cells[64]=='2' && cells[65]=='0' && cells[126]==0x2192);
    assert(cells[192]==0xbf && cells[193]==0xa0 && cells[256]=='B');
    assert(cells[960]=='>' && cells[1023]==0xe2);
}
