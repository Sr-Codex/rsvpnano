// Gerado por tools/generate_colmeia_phosphor.py. Phosphor Icons 2.1.1 (MIT) e Lume.
#pragma once

#include "ui/icons/EmojiSprites.generated.h"

namespace icons::colmeia {
    // Cobertura alfa de 0 a 15, por linhas. O pixel da esquerda ocupa o nibble alto.
    inline constexpr int kLado = 48;
    inline constexpr int kLadoGlifo = 34;
    extern const uint8_t kDisco[kLado * kLado / 2];
    const uint8_t* glifo(icons::emoji::Id id);
}
