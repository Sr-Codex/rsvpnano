#pragma once

#include <array>
#include <bitset>
#include <map>
#include "tempo/HabitosVista.h"

namespace tempo {
    struct MesHabitos {
        explicit MesHabitos(int chave);
        Data inicio;
        int primeiro; // coluna do dia 1, domingo = 0
        int dias;
        int linhas() const { return (primeiro + dias + 6) / 7; }
    };

    constexpr int kSemanasHabitos = 12;
    using DiasRecentes = std::bitset<7 * kSemanasHabitos>; // índice zero = hoje
    constexpr int diasAtrasNaGrade(int diaDaSemanaHoje, int coluna, int linha) {
        return 7 * (kSemanasHabitos - 1 - coluna) + diaDaSemanaHoje - linha;
    }

    enum class EstadoDiaHabito { SemRegistro, Parcial, Completo, ComRegistro }; // ComRegistro: meta desconhecida
    struct HistoricoHabito {
        uint32_t dias = 0;
        std::string nome;
        DiasRecentes recentes;           // pelo menos um registro feito
        DiasRecentes comMeta, completos;
        std::array<uint32_t, 2> diasMesesAnteriores{}; // [0] mês anterior, [1] dois meses antes
        EstadoDiaHabito estadoDia(int diasAtras) const;
    };
    struct SequenciaHabito {
        int dias;
        bool apenasRegistros;   // a meta do dia anterior não está no log; conta dias com algum registro
        bool limiteInferior;    // o histórico pode estender a sequência além desta contagem
    };
    SequenciaHabito sequenciaHabito(const HistoricoHabito* historico, ProgressoHabito hoje, int diasAnterioresCarregados);
    using DiasPorHabito = std::map<std::string, HistoricoHabito, std::less<>>;
    inline uint32_t bitDia(int dia) { return uint32_t{1} << (dia - 1); }
    void incluirDia(DiasPorHabito& dias, int diaDoMes, int diasAtras, std::vector<EventoLog>& eventos,
                    int mesesAtras = 0);
    std::optional<size_t> horarioDoCartao(const Estado& e, std::string_view id, int minuto,
                                          std::optional<int> horarioEscolhido);
} // namespace tempo
