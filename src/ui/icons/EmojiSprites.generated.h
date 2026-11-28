// Gerado por tools/generate_emoji_sprites.py — NAO editar a mao.
// Fluent Emoji (Microsoft, MIT) e desenhos de Hábitos do projeto. Ver THIRD_PARTY_LICENSES.md.
#pragma once
#include <cstdint>

namespace icons::emoji {
enum class Id : uint8_t {
    Bullseye,
    Droplet,
    Shoe,
    Meditation,
    Barbell,
    Coffee,
    Laptop,
    Microscope,
    Book,
    Toothbrush,
    Pill,
    Meal,
    Bottle,
    Sun,
    Brain,
    Calendar,
    Prohibited,
    Check,
    Seedling,
    NoSnacks,
    DailySmile,
    ClosedNotebook,
    PinkLotus,
    PlanCalendar,
    PositivePerson,
    Unknown,
};
inline constexpr unsigned kNumEmojis = 26;

// Sprite lado x lado: `rgb` = RGB565 (nao pre-multiplicado, pontilhado), `alfa` = 0..255. Linhas contiguas.
struct Sprite {
    Id id;
    uint8_t lado;
    const uint16_t* rgb;
    const uint8_t* alfa;
};
inline constexpr unsigned kNumSprites = 46;
extern const Sprite kSprites[kNumSprites];   // ordenados por (id, lado)

} // namespace icons::emoji
