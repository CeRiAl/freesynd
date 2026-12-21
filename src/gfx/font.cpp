/************************************************************************
 *                                                                      *
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".       *
 *                                                                      *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>              *
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>   *
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>              *
 *   Copyright (C) 2011  Joey Parrish  <joey.parrish@gmail.com>         *
 *                                                                      *
 *    This program is free software;  you can redistribute it and / or  *
 *  modify it  under the  terms of the  GNU General  Public License as  *
 *  published by the Free Software Foundation; either version 2 of the  *
 *  License, or (at your option) any later version.                     *
 *                                                                      *
 *    This program is  distributed in the hope that it will be useful,  *
 *  but WITHOUT  ANY WARRANTY;  without even  the implied  warranty of  *
 *  MERCHANTABILITY  or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU  *
 *  General Public License for more details.                            *
 *                                                                      *
 *    You can view the GNU  General Public License, online, at the GNU  *
 *  project's  web  site;  see <http://www.gnu.org/licenses/gpl.html>.  *
 *  The full text of the license is also included in the file COPYING.  *
 *                                                                      *
 ************************************************************************/

#include "utils/file.h"
#include "font.h"
#include "screen.h"
#include "cp437.h"

#include <stdlib.h>
#include <fstream>
#include <vector>

namespace {
const int firstHangul = 0xac00;
const int lastHangul = 0xd7a3;
const int syllables = lastHangul - firstHangul + 1;

// Galmuri11 and 14 (SIL OFL, data/lang/Galmuri-OFL.md). Each row is two
// bytes, most significant pixel first. Load only on first Korean text.
struct HangulFont {
    uint8 rows[syllables * (11 + 14)][2];
    bool loaded;

    HangulFont() {
        std::ifstream file(File::dataFullPath("lang/hangul.bin").c_str(), std::ios::binary);
        file.read(reinterpret_cast<char *>(rows), sizeof(rows));
        loaded = file.good();
        if (!loaded)
            fprintf(stderr, "Cannot read lang/hangul.bin\n");
    }
};

int hangulAdvance(int height) {
    return height >= 22 ? 24 : (height >= 14 ? 16 : 12);
}

// The DOS fonts use the full width of 'A' for a space. That leaves
// gaps wider than a syllable in Korean, especially in briefing text.
bool hasHangul(const char *text, bool dos) {
    if (!dos) {
        for (auto c = reinterpret_cast<const unsigned char *>(text); *c; ++c)
            if (*c >= 0xea && *c <= 0xed)
                return true;
    }
    return false;
}

int spaceAdvance(Sprite *a, int sc, const char *text, bool dos) {
    if (hasHangul(text, dos)) return hangulAdvance(a->height() * sc) / 3;
    return (a->width() - 1) * sc;
}

// Use the same palette as the current sprite set (including highlights).
uint8 inkColor(Sprite *sample) {
    std::vector<uint8> pixels(sample->width() * sample->height());
    sample->data(&pixels[0]);
    for (size_t i = 0; i < pixels.size(); ++i)
        if (pixels[i] != 255)
            return pixels[i];
    return 252;
}

int drawHangul(int x, int y, int code, int height, uint8 ink, bool menu = false) {
    static const HangulFont font;
    const int advance = hangulAdvance(height);
    const int scale = advance == 24 ? 2 : 1;
    const int glyphSize = advance == 16 ? 14 : 11;
    const int start = (glyphSize == 14 ? syllables * 11 : 0) + (code - firstHangul) * glyphSize;
    y += (height - glyphSize * scale) / 2;
    for (int shadow = menu ? 1 : 0; shadow >= 0; --shadow) {
        for (int j = 0; j < glyphSize; ++j) {
            const uint8 *row = font.rows[start + j];
            for (int i = 0; i < glyphSize; ++i) {
                bool pixel = font.loaded ? (row[i / 8] & (128 >> (i % 8))) != 0
                                         : i == 0 || j == 0 || i == glyphSize-1 || j == glyphSize-1;
                if (pixel)
                    g_Screen.drawRect(x + i * scale + shadow, y + j * scale + shadow,
                                      scale, scale, shadow ? 0 : ink);
            }
        }
    }
    return advance;
}
}

FontRange::FontRange()
{
    memset(char_present_, 0, sizeof(char_present_));
}

FontRange::FontRange(const std::string& valid_chars)
{
    // turn description valid_chars into bitfield char_present_
    memset(char_present_, 0, sizeof(char_present_));
    size_t pos = 0;
    while (pos < valid_chars.size()) {
        // skip commas if we are pointing to any.
        while (pos < valid_chars.size() && valid_chars[pos] == ',') pos++;

        size_t it = valid_chars.find(',', pos);
        size_t next_pos;
        if (it == std::string::npos) {
            // there is no next section.
            next_pos = valid_chars.size();
        } else {
            // there is a next section, and we'll point to
            // the comma on the start of the next loop.
            next_pos = it;
        }

        // each section can be a single number, or a range of numbers.
        // numbers can be in decimal or hex with the prefix 0x.
        std::string section(valid_chars, pos, next_pos - pos);

        it = section.find('-');
        if (it == std::string::npos) {
            // single value.
            char *endptr = NULL;
            unsigned char value = (uint8)strtol(section.c_str(), &endptr, 0);
            if (endptr == NULL || *endptr != '\0') {
                fprintf(stderr, "Invalid font range specified: %s\n", valid_chars.c_str());
                return;
            }
            char_present_[value / 32] |= 1 << (value % 32);
        } else {
            // range of values.
            char *endptr = NULL;
            unsigned char start = (uint8)strtol(section.c_str(), &endptr, 0);
            if (endptr == NULL || *endptr != '-') {
                fprintf(stderr, "Invalid font range specified: %s\n", valid_chars.c_str());
                return;
            }
            unsigned char end = (uint8)strtol(section.c_str() + it + 1, &endptr, 0);
            if (endptr == NULL || *endptr != '\0') {
                fprintf(stderr, "Invalid font range specified: %s\n", valid_chars.c_str());
                return;
            }
            unsigned char value;
            for (value = start; value <= end; value++) {
                char_present_[value / 32] |= 1 << (value % 32);
            }
        }

        pos = next_pos;
    }
}

int Font::decode(const unsigned char * &c, bool dos)
{
    if (dos) {
        if (*c == '\0') return 0;
        unsigned char value = *c;
        c++;
        return value;
    }

    int wc = decodeUTF8(c);
    if (wc >= firstHangul && wc <= lastHangul) return wc;
    if (wc < 0 || wc >= (int)sizeof(cp437)) return 0xff;
    if (wc == 0) return 0;
    unsigned char value = cp437[wc];
    if (value == 0) return 0xff;
    return value;
}

// a negative return value is invalid.
// note that the character pointer is passed by reference and advanced
// as bytes from the input stream are consumed.
int Font::decodeUTF8(const unsigned char * &c)
{
    if (*c == '\0') return 0;

    // count the number of contiguous high bits in x.
    unsigned char tmp = *c;
    int count = 0;
    while (tmp & 0x80) {
        tmp <<= 1;
        count++;
    }

    if (count == 0) {
        // this byte is the entire character.
        unsigned int wc = *c;
        c++;
        return wc;
    } else if (count < 2 || count > 6) {
        // this byte is not a valid start for a utf8 sequence.
        c++;
        return -1;
    } else {
        // compute how many of the low bits to keep.
        int bits = 8 - count - 1;
        // start the wide character with these bits.
        unsigned int wc = *c & ((1 << bits) - 1);
        c++;

        // consume the rest of the bytes and add them to this character.
        count--;
        while (count) {
            if (*c == 0) {
                // the input stream ends mid-character.
                return -1;
            }
            if ((*c & 0xc0) != 0x80) {
                // this byte is not a valid continuation of a utf8 sequence.
                return -1;
            }
            wc <<= 6;
            wc |= (*c) & 0x3f;
            c++;
            count--;
        }

        return wc;
    }
}

Sprite *Font::getSprite(unsigned char dos_char) {
    if (range_.in_range(dos_char) == false) {
        // use '?' as default character.
        if (range_.in_range('?') == true) {
            return sprites_->sprite('?' + offset_);
        } else {
            // NULL causes the missing glyph to be skipped.
            // no space will be consumed on-screen.
            return NULL;
        }
    }
    return sprites_->sprite(dos_char + offset_);
}

void Font::setSpriteManager(SpriteManager *sprites, int offset, char base, const FontRange& range) {
    sprites_ = sprites;
    offset_ = offset - base;
    range_ = range;
}

void Font::setSpriteManager(SpriteManager *sprites, int offset, char base, const std::string& valid_chars) {
    setSpriteManager(sprites, offset, base, FontRange(valid_chars));
}

void Font::drawText(int x, int y, const char *text, bool dos, bool x2) {
    int sc = x2 ? 2 : 1;
    int ox = x;
    const unsigned char *c = (const unsigned char *)text;
    int ink = -1;
    for (int cc = decode(c, dos); cc; cc = decode(c, dos)) {
        if (cc >= firstHangul) {
            if (ink < 0) ink = inkColor(getSprite('A'));
            x += drawHangul(x, y, cc, hangulHeight(x2), ink);
            continue;
        }
        if (cc == 0xff) {
            // invalid utf8 code, skip it.
            continue;
        }
        if (cc == ' ') {
            x += spaceAdvance(getSprite('A'), sc, text, dos);
            continue;
        }
        if (cc == '\n') {
            x = ox;
            y += textHeight() - sc;
            continue;
        }
        Sprite *s = getSprite(cc);
        if (s) {
            int y_offset = 0;
            if (cc == ':')
                y_offset = sc;
            else if (cc == '.' || cc == ',')
                y_offset = 4 * sc;
            else if (cc == '-')
                y_offset = 2 * sc;

            s->draw(x, y + y_offset, 0, false, x2);
            
            x += s->width() * sc - sc;
        }
    }
}

int Font::textWidth(const char *text, bool dos, bool x2) {
    int sc = x2 ? 2 : 1;
    int x = 0;
    const unsigned char *c = (const unsigned char *)text;
    for (int cc = decode(c, dos); cc; cc = decode(c, dos)) {
        if (cc >= firstHangul) {
            x += hangulAdvance(hangulHeight(x2));
            continue;
        }
        if (cc == 0xff) {
            // invalid utf8 code, skip it.
            continue;
        }
        if (cc == ' ') {
            x += spaceAdvance(getSprite('A'), sc, text, dos);
            continue;
        }
        Sprite *s = getSprite(cc);
        if (s) {
            x += s->width() * sc - sc;
        }
    }
    return x;
}

int Font::textHeight(bool x2) {
    int sc = x2 ? 2 : 1;
    return getSprite('A')->height() * sc;
}

// SIZE_1 and SIZE_2 both have seven-pixel Latin capitals, but only
// SIZE_1 is used in the tightly spaced 12-pixel inventory rows.
int Font::hangulHeight(bool x2) {
    Sprite *a = getSprite('A');
    return x2 && a->width() <= 5 ? 12 : textHeight(x2);
}

// returns true if given code point is printable with the font
bool Font::isPrintable(uint16 unicode) {
    if (unicode == ' ' || (unicode >= firstHangul && unicode <= lastHangul))
        return true;
    // Text fields capitalize Latin letters before storing them.
    if (unicode >= 'a' && unicode <= 'z') unicode -= 'a' - 'A';
    return unicode < sizeof(cp437) && cp437[unicode] && range_.in_range(cp437[unicode]);
}

MenuFont::MenuFont() : Font() {
}

Sprite *MenuFont::getSprite(unsigned char dos_char, bool highlighted) {
    if (range_.in_range(dos_char) == false) {
        // use '?' as default character.
        if (range_.in_range('?') == true) {
            return sprites_->sprite('?' + (highlighted ? lightOffset_ : offset_));
        } else {
            // NULL causes the missing glyph to be skipped.
            // no space will be consumed on-screen.
            return NULL;
        }
    }
    return sprites_->sprite(dos_char + (highlighted ? lightOffset_ : offset_));
}

void MenuFont::setSpriteManager(SpriteManager *sprites, int darkOffset, int lightOffset, char base,
            const std::string& valid_chars) {
    sprites_ = sprites;
    offset_ = darkOffset - base;
    lightOffset_ = lightOffset - base;
    range_ = FontRange(valid_chars);
}

void MenuFont::drawText(int x, int y, bool dos, const char *text, bool highlighted, bool x2) {
    int sc = x2 ? 2 : 1;
    int ox = x;
    const unsigned char *c = (const unsigned char *)text;
    Sprite *pDef = getSprite('A', false);
    // Bright green and near-white in mselect.pal. The first non-transparent
    // pixel of a Latin sprite is often its dark outline.
    const uint8 ink = highlighted ? 205 : 252;
    const bool korean = hasHangul(text, dos);
    int lineHeight = textHeight() - sc;
    for (int cc = decode(c, dos); cc; cc = decode(c, dos)) {
        if (cc >= firstHangul) {
            x += drawHangul(x, y, cc, hangulHeight(x2), ink, true);
            if (lineHeight < hangulAdvance(hangulHeight(x2))) lineHeight = hangulAdvance(hangulHeight(x2));
            continue;
        }
        if (cc == 0xff) {
            // invalid utf8 code, skip it.
            continue;
        }
        if (cc == ' ') {
            x += spaceAdvance(pDef, sc, text, dos);
            continue;
        }
        if (cc == '\n') {
            x = ox;
            y += lineHeight;
            continue;
        }
        Sprite *s = getSprite(cc, highlighted);
        if (s) {
            // Match Korean punctuation to the text ink and baseline while
            // retaining the sprite advance used by textWidth().
            if (korean && (cc == '.' || cc == ':' || cc == ',')) {
                const int bottom = y + hangulHeight(x2) - sc;
                g_Screen.drawRect(x + 1, bottom - (cc == ':' ? sc : 0), sc, sc, ink);
                if (cc == ':') g_Screen.drawRect(x + 1, bottom - 4 * sc, sc, sc, ink);
                if (cc == ',') g_Screen.drawRect(x, bottom + sc - 1, 1, 1, ink);
                x += s->width() * sc - sc;
                continue;
            }
            int y_offset = 0;
            if (cc == ':')
                y_offset = sc;
            else if (cc == '.' || cc == ',' || cc == '-' || cc == '_')
                y_offset = pDef->height() *sc - getSprite(cc, false)->height() * sc;
            else if (cc == '/') {
                y_offset = (pDef->height() *sc)/2 - (getSprite('/', false)->height() * sc) / 2;
            }

            s->draw(x, y + y_offset, 0, false, x2);
            
            x += s->width() * sc - sc;
        }
    }
}

GameFont::GameFont() :Font() {}

/*!
 * Draw text at the given position. Text will have the specified color.
 * \param x X location
 * \param y Y location
 * \param text The text to draw. It must be in UTF-8.
 * \param toColor The color used to draw the text.
 */
void GameFont::drawText(int x, int y, const char *text, uint8 toColor) {
    int sc = 1;
    int ox = x;
    uint8 fromColor = 252;
    const unsigned char *c = (const unsigned char *)text;
    Sprite *pDef = getSprite('A');
    for (int cc = decode(c, false); cc; cc = decode(c, false)) {
        if (cc >= firstHangul) {
            x += drawHangul(x, y, cc, textHeight(false), toColor);
            continue;
        }
        if (cc == 0xff) {
            // invalid utf8 code, skip it.
            continue;
        }
        if (cc == ' ') {
            // If char is a space, only move the drawing origin to the left
            x += spaceAdvance(pDef, sc, text, false);
            continue;
        }
        if (cc == '\n') {
            // If char is a space, only move the drawing origin to the next line
            x = ox;
            y += textHeight() - sc;
            continue;
        }
        // get the sprite for the caracter
        Sprite *s = getSprite(cc);
        if (s) {
            int y_offset = 0;
            // Add some offset correct for special caracters as ':' '.' ',' '-'
            if (cc == ':')
                y_offset = sc;
            else if (cc == '.' || cc == ',' || cc == '-')
                y_offset = pDef->height() *sc - getSprite(cc)->height() * sc;
            else if (cc == '/') {
                y_offset = (pDef->height() *sc)/2 - (getSprite('/')->height() * sc) / 2;
            }

            uint8 *data = new uint8[s->width() * s->height()];
            s->data(data);

            // Change original color to the specified color
            for (int i = 0; i < s->width() * s->height(); i++)
                data[i] = (data[i] == fromColor ? toColor : 255);

            // draw modified sprite
            g_Screen.blit(x, y + y_offset, s->width(), s->height(), data);

            delete[] data;

            x += s->width() * sc - sc;
        }
    }
}

HChar::HChar():width_(0), height_(0), bits_(0) {
}

HChar::~HChar() {
    if (bits_)
        delete[] bits_;
}

void HChar::set(int w, int h, uint8 *data) {
    width_ = w;
    height_ = h;
    if (data) {
        int stride = w < 9 ? 1 : 2;
        bits_ = new bool[width_ * height_];
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                if (data[y * stride + (x / 8)] & (128 >> (x % 8)))
                    bits_[width_ * y + x] = true;
                else
                    bits_[width_ * y + x] = false;
            }
        }
    }
}

int HChar::draw(int x, int y, uint8 color) {
    if (bits_) {
        for (int j = 0; j < height_; j++) {
            for (int i = 0; i < width_; i++) {
                if (bits_[width_ * j + i])
                    g_Screen.setPixel(x + i, y + j, color);
            }
        }
    }
    return width_;
}

HFont::HFont() {

}

HFont::~HFont() {

}

void HFont::load() {
    int size;
    uint8 *data = File::loadOriginalFile("hfnt01.dat", size);
    for (int i = 0; i < 128; i++) {
        if (data[i * 5] || data[i * 5 + 1]) {
            if (data[i * 5] == 0xff && data[i * 5 + 1] == 0xff)
                characters[i].set(data[i * 5 + 2], data[i * 5 + 3], NULL);
            else
                characters[i].set(data[i * 5 + 2], data[i * 5 + 3],
                                  data +
                                  (data[i * 5] | (data[i * 5 + 1] << 8)));
        }
    }
    delete[] data;
}

void HFont::drawText(int x, int y, const char *str, uint8 color) {
    while (*str) {
        if (characters.find(*str) != characters.end())
            x += characters[*str].draw(x, y, color);

        str++;
    }
}
