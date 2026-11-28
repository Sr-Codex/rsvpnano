#include "tempo/HabitosMes.h"

#include <algorithm>

namespace tempo {
    MesHabitos::MesHabitos(int chave) : inicio{chave / 12, chave % 12 + 1, 1} {
        primeiro = (diaDaSemana(inicio) + 1) % 7;
        const int seguinte = chave + 1;
        dias = int(diaSerial({seguinte / 12, seguinte % 12 + 1, 1}) - diaSerial(inicio));
    }

    void incluirDia(DiasPorHabito& dias, int diaDoMes, int diasAtras, std::vector<EventoLog>& eventos, int mesesAtras) {
        const bool noHistorico = diasAtras >= 0 && diasAtras < int(DiasRecentes{}.size());
        const bool noMes = diaDoMes >= 1 && diaDoMes <= 31 && mesesAtras >= 0 && mesesAtras <= 2;
        const auto mascaraDoMes = [mesesAtras](HistoricoHabito& habito) -> uint32_t& {
            return mesesAtras == 0 ? habito.dias : habito.diasMesesAnteriores[mesesAtras - 1];
        };
        std::map<std::string, ProgressoHabito, std::less<>> progresso;
        // Usa a última meta gravada, inclusive quando a última ação foi um Desfazer.
        if (noHistorico) {
            for (const auto& ev : eventos)
                if (ev.tipo == "habito" && !ev.projetoId.empty() && ev.metaHabito.value_or(0) > 0)
                    progresso[ev.projetoId].total = *ev.metaHabito;
        }
        // A entrada é o arquivo inteiro da data. Uma releitura pode conter um Desfazer novo.
        for (auto& [id, h] : dias) {
            if (noMes) mascaraDoMes(h) &= ~bitDia(diaDoMes);
            if (noHistorico) {
                h.recentes.reset(diasAtras);
                h.comMeta.reset(diasAtras);
                h.completos.reset(diasAtras);
            }
        }
        removerDesfeitos(eventos);
        for (const auto& ev : eventos) {
            // O log de hábito só é emitido por uma ação registrada (inclui a feita fora da janela).
            if (ev.tipo == "habito" && !ev.projetoId.empty() &&
                (ev.resultado == "no_horario" || ev.resultado == "atrasado" || ev.resultado == "esquecido")) {
                auto& habito = dias[ev.projetoId];
                if (noMes) mascaraDoMes(habito) |= bitDia(diaDoMes);
                if (noHistorico) {
                    habito.recentes.set(diasAtras);
                    auto& p = progresso[ev.projetoId];
                    ++p.feitas;
                    habito.comMeta.set(diasAtras, p.total > 0);
                    habito.completos.set(diasAtras, p.completo());
                }
                if (habito.nome.empty()) habito.nome = ev.projeto;
            }
        }
    }

    EstadoDiaHabito HistoricoHabito::estadoDia(int diasAtras) const {
        if (diasAtras < 0 || diasAtras >= int(recentes.size()) || !recentes[diasAtras])
            return EstadoDiaHabito::SemRegistro;
        if (!comMeta[diasAtras]) return EstadoDiaHabito::ComRegistro;
        return completos[diasAtras] ? EstadoDiaHabito::Completo : EstadoDiaHabito::Parcial;
    }

    SequenciaHabito sequenciaHabito(const HistoricoHabito* historico, ProgressoHabito hoje, int diasAnterioresCarregados) {
        const int limite = std::clamp(diasAnterioresCarregados, 0, int(DiasRecentes{}.size()) - 1);
        int dias = hoje.completo() ? 1 : 0;
        for (int i = 1; i <= limite; ++i) {
            const auto estado = historico ? historico->estadoDia(i) : EstadoDiaHabito::SemRegistro;
            if (estado == EstadoDiaHabito::ComRegistro) {
                if (i > 1) return {dias, false, true}; // dias completos recentes, seguidos de um dia incerto
                dias = hoje.feitas > 0 ? 1 : 0;
                while (i <= limite && historico->recentes[i]) {
                    ++dias;
                    ++i;
                }
                return {dias, true, i > limite};
            }
            if (estado != EstadoDiaHabito::Completo) return {dias, false, false};
            ++dias;
        }
        return {dias, false, dias > 0};
    }

    std::optional<size_t> horarioDoCartao(const Estado& e, std::string_view id, int minuto,
                                          std::optional<int> horarioEscolhido) {
        std::optional<size_t> melhor;
        int prioridade = 99;
        for (size_t i = 0; i < e.dia.ocorrencias.size(); ++i) {
            const auto& oc = e.dia.ocorrencias[i];
            if (oc.habitoId != id) continue;
            if (horarioEscolhido && oc.minuto == *horarioEscolhido) return i;
            const auto fase = faseDaOcorrencia(oc, minuto);
            const int p = fase == FaseOcorrencia::Agora      ? 0
                          : fase == FaseOcorrencia::Atrasada ? 1
                          : fase == FaseOcorrencia::Futura   ? 2
                          : fase == FaseOcorrencia::Perdida  ? 3
                                                             : 4;
            if (p < prioridade) {
                melhor = i;
                prioridade = p;
            }
        }
        return melhor;
    }
} // namespace tempo
