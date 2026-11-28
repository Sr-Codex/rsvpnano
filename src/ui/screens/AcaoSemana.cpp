#include "ui/screens/AcaoSemana.h"

#include <utility>

namespace screens {
    bool ocorrenciaExigeConfirmacao(const tempo::OcorrenciaDia& oc) {
        if (tempo::exigeConfirmacao(oc.tipo) ||
            tempo::iconeDoHabito(oc.tipo, oc.nome, oc.iconRes) == tempo::IconeHabito::Capsula) return true;
        // Alguns hábitos chegam do TickTick como "Geral", inclusive doses sem ícone.
        const auto nome = tempo::normalizarNome(oc.nome);
        for (size_t inicio = 0; inicio < nome.size();) {
            const auto fim = nome.find(' ', inicio);
            const auto palavra = std::string_view(nome).substr(inicio, fim - inicio);
            if (palavra == "dose" || palavra == "doses" || palavra.starts_with("medicamento") ||
                palavra.starts_with("comprimido") || palavra.starts_with("capsula")) return true;
            if (fim == std::string::npos) break;
            inicio = fim + 1;
        }
        return false;
    }

    std::optional<size_t> ocorrenciaParaCheck(const tempo::Estado& e, std::string_view id, int minuto) {
        if (e.dia.fechado) return std::nullopt;
        std::optional<size_t> primeira;
        const auto ordem = [](const tempo::OcorrenciaDia& oc) {
            return std::pair{oc.minuto < 0 ? 24 * 60 : oc.minuto, oc.indice};
        };
        for (size_t i = 0; i < e.dia.ocorrencias.size(); ++i) {
            const auto& oc = e.dia.ocorrencias[i];
            if (oc.habitoId != id || oc.feita || oc.status != tempo::StatusHabito::Pendente ||
                !tempo::montarCartao(e, minuto, i).podeFeito) continue;
            if (!primeira || ordem(oc) < ordem(e.dia.ocorrencias[*primeira])) primeira = i;
        }
        return primeira;
    }

    std::optional<size_t> proximaOcorrenciaSemana(const tempo::Estado& e, std::string_view id, int minuto) {
        if (e.dia.fechado) return std::nullopt;
        std::optional<size_t> proxima, atrasada, livre;
        for (size_t i = 0; i < e.dia.ocorrencias.size(); ++i) {
            const auto& oc = e.dia.ocorrencias[i];
            if (oc.habitoId != id || oc.feita || oc.status != tempo::StatusHabito::Pendente) continue;
            if (oc.minuto < 0) {
                if (!livre) livre = i;
            } else if (oc.minuto >= minuto) {
                if (!proxima || oc.minuto < e.dia.ocorrencias[*proxima].minuto) proxima = i;
            } else if (!atrasada || oc.minuto > e.dia.ocorrencias[*atrasada].minuto) {
                atrasada = i;
            }
        }
        if (proxima) return proxima;
        return atrasada ? atrasada : livre;
    }
} // namespace screens
