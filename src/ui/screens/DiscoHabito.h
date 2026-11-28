#pragma once

#include <cstdint>
#include "ui/AnelSuave.h"
#include "ui/icons/EmojiSprites.generated.h"

class Arduino_GFX;

namespace screens::colmeia {
    struct Paleta {
        ui::anel::Rgb topo, base, tinta;
    };

    // corTickTick = RGB de 24 bits ou -1 quando o hábito não tem cor válida.
    Paleta paleta(icons::emoji::Id simbolo, int32_t corTickTick);
    void desenharDisco(Arduino_GFX& g, int cx, int cy, icons::emoji::Id simbolo, const Paleta& cores, uint16_t fundo);
}
