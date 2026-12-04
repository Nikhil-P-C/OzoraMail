// ui/Theme.h - Material-3-style colour roles, light and dark. Every widget reads colours from here, never hard-codes.
#pragma once
#include "core/Util.h"

namespace om {

struct Theme {
    bool dark = false;
    Color bg, surface, surfaceDim, container, containerHigh, onSurface, onSurfaceVar, outline, outlineVar,
          primary, onPrimary, primaryContainer, onPrimaryContainer, selected, error, errorContainer, star, scrim,
          ok, warn, link, chip;

    static Theme light() {
        Theme t; t.dark = false;
        t.bg = hex(0xFFFFFF); t.surface = hex(0xFFFFFF); t.surfaceDim = hex(0xF6F8FC); t.container = hex(0xEAF1FB); t.containerHigh = hex(0xDDE3EA);
        t.onSurface = hex(0x1F1F1F); t.onSurfaceVar = hex(0x5F6368); t.outline = hex(0x747775); t.outlineVar = hex(0xDADCE0);
        t.primary = hex(0x5B4BDB); t.onPrimary = hex(0xFFFFFF); t.primaryContainer = hex(0xE3DFFF); t.onPrimaryContainer = hex(0x1B0F6B);
        t.selected = hex(0xE8E4FF); t.error = hex(0xB3261E); t.errorContainer = hex(0xF9DEDC); t.star = hex(0xF4B400); t.scrim = rgb(0, 0, 0, 100);
        t.ok = hex(0x1E8E3E); t.warn = hex(0xE37400); t.link = hex(0x1A5FD0); t.chip = hex(0xF1F3F4);
        return t;
    }
    static Theme darkTheme() {
        Theme t; t.dark = true;
        t.bg = hex(0x131314); t.surface = hex(0x131314); t.surfaceDim = hex(0x1B1B1D); t.container = hex(0x1E1F20); t.containerHigh = hex(0x2B2C2E);
        t.onSurface = hex(0xE3E3E3); t.onSurfaceVar = hex(0xA8ABAF); t.outline = hex(0x8E918F); t.outlineVar = hex(0x3C4043);
        t.primary = hex(0xB8B0FF); t.onPrimary = hex(0x2A1C9E); t.primaryContainer = hex(0x403797); t.onPrimaryContainer = hex(0xE3DFFF);
        t.selected = hex(0x32305A); t.error = hex(0xF2B8B5); t.errorContainer = hex(0x8C1D18); t.star = hex(0xF4B400); t.scrim = rgb(0, 0, 0, 150);
        t.ok = hex(0x81C995); t.warn = hex(0xFDD663); t.link = hex(0x8AB4F8); t.chip = hex(0x2B2C2E);
        return t;
    }
};

// Avatar / label palette (same hues in both themes).
inline Color avatarColor(const std::string& key) {
    static const uint32_t pal[] = {0xE8710A, 0x1A73E8, 0x188038, 0xA142F4, 0xD93025, 0x00897B, 0xC2185B, 0x5E35B1, 0x00838F, 0x7CB342, 0xF9A825, 0x6D4C41};
    return hex(pal[fnv1a(lower(key)) % (sizeof pal / sizeof pal[0])]);
}

} // namespace om
