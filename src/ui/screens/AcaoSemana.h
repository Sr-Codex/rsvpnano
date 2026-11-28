#pragma once

#include "tempo/HabitosVista.h"

namespace screens {
    bool ocorrenciaExigeConfirmacao(const tempo::OcorrenciaDia& oc);
    std::optional<size_t> ocorrenciaParaCheck(const tempo::Estado& e, std::string_view id, int minuto);
    std::optional<size_t> proximaOcorrenciaSemana(const tempo::Estado& e, std::string_view id, int minutoAgora);
} // namespace screens
