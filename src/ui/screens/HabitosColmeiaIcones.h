#pragma once

#include <optional>
#include <string_view>

#include "tempo/HabitosVista.h"
#include "ui/icons/EmojiSprites.generated.h"

namespace screens {
    // Recursos com representação própria nas fichas (16 e 20 px) e na Colmeia (31 px).
    std::optional<icons::emoji::Id> emojiDoRecursoTickTick(std::string_view iconRes);

    // Seleciona um sprite disponível no firmware a partir dos dados do hábito.
    icons::emoji::Id emojiDaColmeia(std::string_view nome, std::string_view iconRes, tempo::IconeHabito icone);
}
