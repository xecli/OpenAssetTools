#pragma once

#include "Game/IW5Xenon/MaterialTypesIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // TU24 serializes every glyph as six one-byte metrics followed by four
    // big-endian floats. The host form is pointer-free and byte-identical, so a
    // decoded array can live wherever the loader places it.
    struct Glyph
    {
        std::uint16_t letter;
        std::int8_t x0;
        std::int8_t y0;
        std::uint8_t dx;
        std::uint8_t pixelWidth;
        std::uint8_t pixelHeight;
        float s0;
        float t0;
        float s1;
        float t1;
    };

    // Fixed 32-bit Xenon serialization layout of Font_s. The 24-byte root is
    // read by the single 0x18 Load_Stream call at 0x821D5520
    // (base loader 0x821D5500). Field use follows from the reads in
    // that function: +0x00 string (0x821D553C), +0x08 glyph count
    // (0x821D55B0), +0x0C and +0x10 Material pointer loaders (0x821D5554,
    // 0x821D5568), +0x14 glyph array (0x821D558C..0x821D55C0). +0x04 is only
    // ever copied as an opaque 32-bit word, so its field name comes from the
    // shared PC schema.
    struct FontWire
    {
        std::uint32_t fontName;
        std::int32_t pixelHeight;
        std::int32_t glyphCount;
        std::uint32_t material;
        std::uint32_t glowMaterial;
        std::uint32_t glyphs;
    };

    struct Font
    {
        const char* fontName;
        std::int32_t pixelHeight;
        std::int32_t glyphCount;
        Material* material;
        Material* glowMaterial;
        Glyph* glyphs;
    };

    static_assert(sizeof(FontWire) == 24u);
    static_assert(offsetof(FontWire, fontName) == 0x00u);
    static_assert(offsetof(FontWire, pixelHeight) == 0x04u);
    static_assert(offsetof(FontWire, glyphCount) == 0x08u);
    static_assert(offsetof(FontWire, material) == 0x0Cu);
    static_assert(offsetof(FontWire, glowMaterial) == 0x10u);
    static_assert(offsetof(FontWire, glyphs) == 0x14u);
    static_assert(sizeof(Glyph) == 24u);
    static_assert(offsetof(Glyph, letter) == 0x00u);
    static_assert(offsetof(Glyph, dx) == 0x04u);
    static_assert(offsetof(Glyph, s0) == 0x08u);
    static_assert(offsetof(Glyph, t1) == 0x14u);
} // namespace IW5Xenon
