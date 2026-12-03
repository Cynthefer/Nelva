#include "nelva/gfx/theme.h"

static const nelva_theme_t obsidian = {
    .bg           = 0xFF18181B,
    .panel        = 0xFF27272A,
    .border       = 0xFF3F3F46,
    .text         = 0xFFE4E4E7,
    .text_dim     = 0xFF71717A,
    .accent       = 0xFFF97316,
    .accent_hover = 0xFFFB923C
};

const nelva_theme_t *nelva_theme_obsidian(void) {
    return &obsidian;
}