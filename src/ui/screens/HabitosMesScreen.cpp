#include "ui/screens/HabitosMesScreen.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>

#include "storage/tempo/TempoStorage.h"
#include "tempo/Relogio.h"
#include "ui/ClippedGfx.h"
#include "ui/FormaSuaveGfx.h"
#include "ui/Rgb565.h"
#include "ui/SansFont.h"
#include "ui/screens/AcaoSemana.h"
#include "ui/screens/DiscoHabito.h"
#include "ui/screens/HabitosColmeiaIcones.h"
#include "ui/screens/HabitosIcones.h"

namespace screens {
    namespace {
        using ui::Rect;
        using ui::TextAlign;
        using ui::themes::rgb565;
        namespace ic = icones;

        constexpr auto fundo = rgb565(16, 16, 25), painel = rgb565(32, 32, 43), borda = rgb565(54, 54, 65);
        constexpr auto tinta = rgb565(240, 240, 246), mudo = rgb565(170, 171, 188), lilas = rgb565(185, 170, 255);
        constexpr auto futuro = rgb565(72, 72, 84), chip = rgb565(41, 40, 52);
        constexpr const char* meses[] = {"Janeiro", "Fevereiro", "Março",    "Abril",   "Maio",     "Junho",
                                         "Julho",   "Agosto",    "Setembro", "Outubro", "Novembro", "Dezembro"};
        constexpr const char* curtos[] = {"Jan", "Fev", "Mar", "Abr", "Mai", "Jun",
                                          "Jul", "Ago", "Set", "Out", "Nov", "Dez"};
        constexpr const char* semana[] = {"Seg", "Ter", "Qua", "Qui", "Sex", "Sáb", "Dom"};
        constexpr const char* abas[] = {"Mês", "5 dias", "Semanas"};
        constexpr auto fundoSemana = rgb565(16, 17, 19);
        constexpr auto tabelaCinco = rgb565(23, 23, 27), divisoriaCinco = rgb565(46, 46, 51);
        constexpr auto cinzaSemana = rgb565(174, 174, 178);

        constexpr Rect area(int x, int y, int w, int h) { return {int16_t(x), int16_t(y), int16_t(w), int16_t(h)}; }
        uint32_t hash(std::string_view s, uint32_t base = 0) { return ui::Context::signature(s, base); }

        // A área recebida pelo callback pode ser uma faixa do buffer do LCD.
        struct Pintor {
            ui::Context& ui;
            Arduino_GFX& g;
            int dx, dy;
            void caixa(Rect r, int raio, uint16_t cor, uint16_t sob, bool contorno = false) {
                ui::forma::retanguloArredondado(g, r.x + dx, r.y + dy, r.w, r.h, raio, cor, sob, contorno, borda);
            }
            void texto(Rect r, std::string_view s, int tamanho, uint16_t cor, uint16_t sob, TextAlign a = TextAlign::Left) {
                ui.drawText(g, ui.prepareText(r, s, tamanho, a, 1), cor, dx, dy, sob);
            }
        };

        template <class Desenhar> void pintarArea(ui::Context& ui, Rect r, Desenhar desenhar, uint16_t base) {
            ui.paint(r, [&](Arduino_GFX& out, Rect alvo) {
                ui::ClippedGfx g(out, alvo);
                ic::Origem origem(alvo.x - r.x, alvo.y - r.y, base);
                Pintor p{ui, g, alvo.x - r.x, alvo.y - r.y};
                g.fillRect(alvo.x, alvo.y, alvo.w, alvo.h, base);
                desenhar(p);
            });
        }

        template <class Desenhar> void pintar(ui::Context& ui, Rect r, uint32_t sig, Desenhar desenhar, uint16_t base = fundo) {
            if (ui.redraw(r, sig, true)) pintarArea(ui, r, desenhar, base);
        }

        struct CartaoMes {
            std::string id, nome;
            tempo::IconeHabito icone;
            uint16_t cor;
            uint32_t dias;
            tempo::DiasRecentes recentes;
            std::optional<icons::emoji::Id> emojiTickTick;

            uint32_t assinaturaVisual() const {
                const auto simbolo = emojiTickTick ? 256U + unsigned(*emojiTickTick) : unsigned(icone);
                return uint32_t(cor) | (simbolo << 16);
            }
        };

        uint16_t tom(std::string_view cor, std::string_view id) {
            const int32_t rgb = tempo::corDoHabito(cor);
            if (rgb >= 0) return rgb565(rgb >> 16, rgb >> 8, rgb);
            static constexpr uint16_t paleta[] = {rgb565(80, 219, 193), rgb565(255, 194, 81),  rgb565(182, 154, 255),
                                                  rgb565(255, 154, 85), rgb565(247, 124, 191), rgb565(128, 182, 255)};
            return paleta[hash(id) % std::size(paleta)];
        }

        constexpr int porColmeia = 10;
        Rect celulaColmeia(int pos, int quantidade, bool pe) {
            // Com dez hábitos, a proposta tem três fileiras de 3, 4 e 3.
            constexpr int fileiras[][3] = {{0,0,0}, {1,0,0}, {2,0,0}, {3,0,0}, {1,2,1}, {2,3,0},
                                            {3,3,0}, {2,3,2}, {3,2,3}, {3,4,2}, {3,4,3}};
            const auto& n = fileiras[quantidade];
            const int total = n[2] ? 3 : n[1] ? 2 : 1;
            int linha = 0;
            while (pos >= n[linha]) {
                pos -= n[linha];
                ++linha;
            }
            const int longo = 320 + (2 * pos + 1 - n[linha]) * 101 / 2;
            const int curto = 86 + (2 * linha + 1 - total) * 51 / 2;
            return pe ? area(curto - 25, longo - 39, 50, 79) : area(longo - 39, curto - 25, 79, 50);
        }

        void calendario(Pintor& p, const tempo::MesHabitos& mes, const CartaoMes& h, uint32_t dias, int hoje, int x, int y, int passoX,
                        int altura, int lado) {
            const int passoY = std::min(lado + 4, (altura - lado) / (mes.linhas() - 1));
            const uint16_t neutro = ic::misturarAlfa(h.cor, painel, 2);
            for (int i = 0; i < 7; ++i)
                p.texto(area(x + i * passoX - 2, y - 17, lado + 4, 15), std::string_view("DSTQQSS").substr(i, 1), 11, mudo,
                        painel, TextAlign::Center);
            for (int d = 1; d <= mes.dias; ++d) {
                int pos = mes.primeiro + d - 1, cx = x + (pos % 7) * passoX, cy = y + (pos / 7) * passoY;
                if (hoje == d) p.caixa(area(cx - 2, cy - 2, lado + 4, lado + 4), 4, tinta, painel);
                uint16_t base = hoje == d ? tinta : painel;
                if (d > hoje) {
                    p.caixa(area(cx, cy, lado, lado), 3, futuro, base);
                    p.caixa(area(cx + 1, cy + 1, lado - 2, lado - 2), 2, painel, futuro);
                } else {
                    p.caixa(area(cx, cy, lado, lado), 3, (dias & tempo::bitDia(d)) ? h.cor : neutro, base);
                }
            }
        }

        void desenharIcone(Pintor& p, const CartaoMes& h, int cx, int cy, int raio, uint16_t base) {
            if (h.emojiTickTick) ic::emoji(p.g, *h.emojiTickTick, cx, cy, 20, base);
            else ic::habito(p.g, h.icone, cx, cy, raio, h.cor, base);
        }

        void badge(Pintor& p, const CartaoMes& h, int x, int y) {
            const auto tomBadge = ic::misturarAlfa(h.cor, painel, 3);
            p.caixa(area(x, y, 28, 28), 14, tomBadge, painel);
            desenharIcone(p, h, x + 14, y + 14, 10, tomBadge);
        }
        std::string diasFeitos(uint32_t dias) { return std::popcount(dias) == 1 ? "dia feito" : "dias feitos"; }

        void cartao(Pintor& p, Rect r, const CartaoMes& h, const tempo::MesHabitos& mes, uint32_t dias, int hoje, bool emPe,
                    std::string_view status) {
            const int x = r.x, y = r.y;
            p.caixa(r, 13, painel, fundo, true);
            badge(p, h, x + 9, y + 8);
            const std::string rotulo = std::string(curtos[mes.inicio.mes - 1]) + " " + std::to_string(mes.inicio.ano);
            p.texto(area(x + 43, y + 6, r.w - 49, 32), rotulo, 17, tinta, painel);
            calendario(p, mes, h, dias, hoje, x + 13, y + 58, emPe ? 20 : 17, emPe ? 68 : 64, emPe ? 10 : 9);
            if (!status.empty()) {
                Rect aviso = emPe ? area(x + 13, y + 124, r.w - 20, 22) : area(x + 120, y + 78, 76, 25);
                p.texto(aviso, status, 13, mudo, painel, emPe ? TextAlign::Left : TextAlign::Center);
                return;
            }
            const auto total = std::to_string(std::popcount(dias));
            if (emPe)
                p.texto(area(x + 13, y + 124, r.w - 20, 22), total + " " + diasFeitos(dias), 13, mudo, painel);
            else {
                p.texto(area(x + 122, y + 60, 68, 39), total, 28, h.cor, painel, TextAlign::Right);
                p.texto(area(x + 119, y + 94, 71, 19), diasFeitos(dias), 13, mudo, painel, TextAlign::Right);
            }
        }

        Rect aba(int i, bool pe, bool semanaHorizontal = false) {
            constexpr int retrato[] = {4, 48, 96, 168}, paisagem[] = {319, 369, 425, 503};
            constexpr int semanaAmpla[] = {117, 161, 210, 280};
            const int* x = pe ? retrato : semanaHorizontal ? semanaAmpla : paisagem;
            return area(x[i], pe ? 32 : 0, x[i + 1] - x[i], pe ? 33 : 35);
        }

        using DiasDaLinha = std::array<tempo::EstadoDiaHabito, 5>;
        DiasDaLinha diasDaLinha(const tempo::HistoricoHabito* historico, tempo::ProgressoHabito hoje) {
            DiasDaLinha dias{};
            if (historico)
                for (int j = 0; j < 4; ++j) dias[j] = historico->estadoDia(4 - j);
            if (hoje.feitas) dias.back() = hoje.completo() ? tempo::EstadoDiaHabito::Completo : tempo::EstadoDiaHabito::Parcial;
            return dias;
        }

        int centroDoDia(int coluna, bool pe) { return pe ? 25 + 30 * coluna : 266 + 82 * coluna; }

        void visto(Pintor& p, int x, int y, float raio, uint16_t cor, uint16_t base) {
            const float cx = x + p.dx, cy = y + p.dy;
            const float xs[] = {cx - raio, cx - raio * .25f, cx + raio};
            const float ys[] = {cy, cy + raio * .7f, cy - raio * .7f};
            ui::forma::polilinha(p.g, xs, ys, 3, raio < 6 ? 1.4f : 2.2f, cor, base);
        }

        Rect alvoHojeCinco(Rect linha, bool pe) {
            const int x = centroDoDia(4, pe);
            return pe ? area(x - 14, linha.y + 78, 30, 43) : area(x - 33, linha.y, 66, linha.h);
        }

        void fundoTabelaCinco(Pintor& p, Rect r) {
            ui::forma::retanguloArredondado(p.g, r.x + p.dx, r.y + p.dy, r.w, r.h, 12, tabelaCinco, fundoSemana, 1,
                                            divisoriaCinco);
        }

        void cabecalhoCincoDias(Pintor& p, Rect r, const tempo::Data& hoje, size_t total, bool pe) {
            p.texto(area(16, r.y + (pe ? 1 : 0), pe ? 140 : 218, pe ? 19 : r.h),
                    std::to_string(total) + (total == 1 ? " hábito" : " hábitos"), 13, cinzaSemana, tabelaCinco);
            const int y = r.y + (pe ? 22 : 1);
            for (int j = 0; j < 5; ++j) {
                const auto data = tempo::dataDeSerial(tempo::diaSerial(hoje) + j - 4);
                const int x = centroDoDia(j, pe);
                const auto cor = j == 4 ? tinta : cinzaSemana;
                const auto dia = std::string_view("STQQSSD").substr(tempo::diaDaSemana(data), 1);
                p.texto(area(x - 14, y, 28, 15), dia, 11, cor, tabelaCinco, TextAlign::Center);
                p.texto(area(x - 14, y + 14, 28, 19), std::to_string(data.dia), j == 4 ? 17 : 15, cor,
                        tabelaCinco, TextAlign::Center);
            }
        }

        void linhaCincoDias(Pintor& p, Rect r, const CartaoMes& h, const DiasDaLinha& dias, bool pe, bool podeRegistrar) {
            p.caixa(area(r.x + 1, r.y, r.w - 2, 1), 0, divisoriaCinco, tabelaCinco);
            const int cy = r.y + (pe ? 39 : r.h / 2);
            const int cx = pe ? 27 : 34;
            const auto corIcone = ic::misturarAlfa(h.cor, tabelaCinco, 3);
            p.caixa(area(cx - 15, cy - 15, 30, 30), 9, corIcone, tabelaCinco);
            desenharIcone(p, h, cx, cy, 10, corIcone);
            const Rect nome = pe ? area(49, r.y + 7, 110, 64) : area(61, r.y + 2, 174, r.h - 4);
            const auto layout = p.ui.prepareText(nome, h.nome, pe ? 17 : 19, TextAlign::Left, 2);
            p.ui.drawText(p.g, layout, tinta, p.dx, p.dy, tabelaCinco);
            const int lado = pe ? 24 : 30;
            const auto neutro = ic::misturarAlfa(h.cor, tabelaCinco, 2);
            const int y = pe ? r.y + 99 : cy;
            for (int j = 0; j < 5; ++j) {
                const int x = centroDoDia(j, pe);
                const auto dia = dias[j];
                const auto cor = dia == tempo::EstadoDiaHabito::Completo ? h.cor
                                 : dia == tempo::EstadoDiaHabito::ComRegistro ? ic::misturarAlfa(h.cor, tabelaCinco, 9)
                                                                             : neutro;
                p.caixa(area(x - lado / 2, y - lado / 2, lado, lado), pe ? 6 : 8, cor, tabelaCinco);
                if (dia == tempo::EstadoDiaHabito::Parcial)
                    ui::forma::circulo(p.g, x + p.dx, y + p.dy, lado / 3, h.cor, cor, cor, 2);
                if (j == 4 && podeRegistrar)
                    visto(p, x, y, dia == tempo::EstadoDiaHabito::Parcial ? 4.5f : 6.f, h.cor, cor);
            }
        }

        Rect checkDoCartao(Rect r) { return area(r.x + r.w - 38, r.y + 8, 30, 30); }

        int larguraDoProgresso(tempo::ProgressoHabito progresso, int largura) {
            if (progresso.completo()) return largura;
            if (!progresso.feitas || !progresso.total) return 0;
            return std::clamp(largura * progresso.feitas / progresso.total, 1, largura - 1);
        }

        void celulaPreenchida(Pintor& p, Rect r, int raio, int preenchido, uint16_t acesa, uint16_t vazia, uint16_t sob) {
            p.caixa(r, raio, preenchido == r.w ? acesa : vazia, sob);
            if (preenchido <= 0 || preenchido >= r.w) return;
            ui::ClippedGfx parte(p.g, area(r.x + p.dx, r.y + p.dy, preenchido, r.h));
            ui::forma::retanguloArredondado(parte, r.x + p.dx, r.y + p.dy, r.w, r.h, raio, acesa, sob);
        }

        void cartaoSemanas(Pintor& p, Rect r, const CartaoMes& h, int diaSemana, bool pe,
                           tempo::ProgressoHabito progresso, bool podeRegistrar) {
            p.caixa(r, 12, painel, fundo, true);
            badge(p, h, r.x + 12, r.y + (pe ? 10 : 23));
            constexpr int ladoCheck = 30;
            const auto botao = checkDoCartao(r);
            const int lado = pe ? 9 : 14, passoX = pe ? 11 : 31, passoY = pe ? 22 : 17;
            const int ultimoX = pe ? r.x + r.w - 12 - lado : botao.x - 12 - lado;
            const int primeiroX = ultimoX - (tempo::kSemanasHabitos - 1) * passoX;
            const int letraX = primeiroX - (pe ? 19 : 26);
            const Rect nome = area(r.x + 12, r.y + (pe ? 43 : 55), pe ? r.w - 24 : letraX - r.x - 24, pe ? 41 : 58);
            const auto layout = p.ui.prepareText(nome, h.nome, pe ? 17 : 21, TextAlign::Left, 2);
            p.ui.drawText(p.g, layout, tinta, p.dx, p.dy, painel);
            const bool completo = progresso.completo();
            const auto corCheck = completo ? h.cor : chip;
            p.caixa(botao, 9, corCheck, painel, !completo);
            visto(p, botao.x + ladoCheck / 2, botao.y + ladoCheck / 2, 7, completo ? fundo : podeRegistrar ? h.cor : mudo, corCheck);
            const auto neutro = ic::misturarAlfa(h.cor, painel, 2);
            for (int linha = 0; linha < 7; ++linha) {
                const int y = r.y + (pe ? 94 : 8) + linha * passoY;
                p.texto(area(letraX, y - 4, 14, lado + 8), std::string_view(semana[linha], 1), 13,
                        linha == diaSemana ? tinta : mudo, painel, TextAlign::Center);
                for (int col = 0; col < tempo::kSemanasHabitos; ++col) {
                    const int atras = tempo::diasAtrasNaGrade(diaSemana, col, linha);
                    const int x = primeiroX + col * passoX;
                    if (!atras) {
                        p.caixa(area(x - 1, y - 1, lado + 2, lado + 2), 4, tinta, painel);
                        celulaPreenchida(p, area(x, y, lado, lado), 3, larguraDoProgresso(progresso, lado), h.cor, neutro, tinta);
                        continue;
                    }
                    const auto cor = atras < 0 ? futuro : h.recentes[atras] ? h.cor : neutro;
                    p.caixa(area(x, y, lado, lado), 3, cor, painel);
                    if (atras < 0) p.caixa(area(x + 1, y + 1, lado - 2, lado - 2), 2, painel, cor);
                }
            }
        }

        std::string hora(int min) {
            if (min < 0) return "Qualquer hora";
            char s[8];
            std::snprintf(s, sizeof s, "%02d:%02d", min / 60, min % 60);
            return s;
        }

        constexpr auto painelSemana = rgb565(24, 30, 41), linhaSemana = rgb565(51, 65, 80);
        constexpr auto textoFrio = rgb565(177, 195, 209);
        constexpr auto checkSemana = area(516, 37, 109, 49), botaoHorarios = area(491, 107, 134, 54);
        constexpr auto nomeSemana = area(249, 39, 262, 45), undoSemana = area(246, 119, 218, 43);

        void gradeCincoSemanas(Pintor& p, const tempo::Data& hoje, const tempo::HistoricoHabito* historico,
                               tempo::ProgressoHabito progresso, uint16_t cor) {
            const auto segunda = tempo::segundaDaSemana(hoje);
            const int diaSemana = tempo::diaDaSemana(hoje);
            const auto faixa = ic::misturarAlfa(cor, painelSemana, 3);
            const auto vazia = ic::misturarAlfa(cor, painelSemana, 2);
            p.caixa(area(178, 38, 36, 127), 8, faixa, painelSemana);
            for (int linha = 0; linha < 7; ++linha)
                p.texto(area(9, 58 + linha * 15, 15, 16), std::string_view("STQQSSD").substr(linha, 1),
                        11, linha == diaSemana ? tinta : textoFrio, painelSemana, TextAlign::Center);
            int ultimoMes = 0;
            for (int col = 0; col < 5; ++col) {
                const bool atual = col == 4;
                const int semanasAtras = 4 - col;
                const auto inicio = tempo::dataDeSerial(segunda - 7 * semanasAtras);
                const int cx = 44 + 38 * col;
                const auto base = atual ? faixa : painelSemana;
                std::string rotulo = std::to_string(inicio.dia);
                if (ultimoMes != inicio.mes) rotulo += " " + std::string(curtos[inicio.mes - 1]);
                ultimoMes = inicio.mes;
                p.texto(area(cx - 19, 38, 38, 19), rotulo, 11, atual ? cor : textoFrio, base, TextAlign::Center);
                for (int linha = 0; linha < 7; ++linha) {
                    const int x = cx - 8, y = 60 + linha * 15, atraso = 7 * semanasAtras + diaSemana - linha;
                    const auto celula = area(x, y, 16, 12);
                    if (atraso < 0) {
                        p.caixa(celula, 4, linhaSemana, base);
                        p.caixa(area(x + 1, y + 1, 14, 10), 3, painelSemana, linhaSemana);
                        continue;
                    }
                    const bool hojeAqui = atraso == 0;
                    const auto estado = historico ? historico->estadoDia(atraso) : tempo::EstadoDiaHabito::SemRegistro;
                    int preenchido = estado == tempo::EstadoDiaHabito::SemRegistro ? 0 : estado == tempo::EstadoDiaHabito::Parcial ? 8 : 16;
                    if (hojeAqui) {
                        preenchido = larguraDoProgresso(progresso, 16);
                        p.caixa(area(x - 2, y - 2, 20, 16), 5, tinta, base);
                    }
                    const auto bordaCelula = hojeAqui ? tinta : base;
                    const auto acesa = !hojeAqui && estado == tempo::EstadoDiaHabito::ComRegistro
                                     ? ic::misturarAlfa(cor, painelSemana, 9) : cor;
                    celulaPreenchida(p, celula, 4, preenchido, acesa, vazia, bordaCelula);
                }
            }
        }

        std::string rotuloProximoRegistro(tempo::ProgressoHabito progresso, const tempo::OcorrenciaDia* oc, int minuto) {
            if (!progresso.total) return {};
            if (progresso.completo()) return "Concluído hoje";
            if (!oc) return "Sem pendências";
            if (oc->minuto < 0) return "Sem horário fixo";
            std::string horario = hora(oc->minuto);
            horario[2] = 'h';
            return (oc->minuto >= minuto ? "Próximo às " : "Pendente às ") + horario;
        }

        void resumoSemanal(Pintor& p, const CartaoMes& h, tempo::ProgressoHabito progresso,
                           std::string_view proximo, bool desfazer, bool podeRegistrar) {
            const auto badge = ic::misturarAlfa(h.cor, painelSemana, 4);
            p.caixa(area(252, 43, 34, 34), 17, badge, painelSemana);
            desenharIcone(p, h, 269, 60, 11, badge);
            const Rect nome = area(294, 39, 216, 44);
            const bool longo = ui::sans::width(h.nome, ui::sans::font(26)) > nome.w;
            const auto texto = p.ui.prepareText(nome, h.nome, longo ? 17 : 26, TextAlign::Left, longo ? 2 : 1);
            p.ui.drawText(p.g, texto, tinta, p.dx, p.dy, painelSemana);
            const bool completo = progresso.completo();
            const auto baseCheck = completo ? h.cor : ic::misturarAlfa(h.cor, painelSemana, podeRegistrar ? 4 : 1);
            const auto corCheck = completo ? fundoSemana : podeRegistrar ? h.cor : cinzaSemana;
            ui::forma::retanguloArredondado(p.g, 531 + p.dx, 43 + p.dy, 91, 35, 10, baseCheck, painelSemana, 1,
                                            completo ? h.cor : podeRegistrar ? corCheck : linhaSemana);
            visto(p, 552, 60, 7.5f, corCheck, baseCheck);
            p.texto(area(564, 43, 54, 35), completo ? "Feito" : "Hoje", 16, corCheck, baseCheck, TextAlign::Center);
            if (progresso.total) {
                const auto contagem = std::to_string(progresso.feitas) + " de " + std::to_string(progresso.total);
                const int largura = ui::sans::width(contagem, ui::sans::font(26)) + 3;
                p.texto(area(251, 82, largura, 37), contagem, 26, h.cor, painelSemana);
                p.texto(area(258 + largura, 84, 163, 34), progresso.total == 1 ? "registro hoje" : "registros hoje",
                        17, tinta, painelSemana);
            } else {
                p.texto(area(251, 82, 338, 37), "Sem registros previstos", 19, tinta, painelSemana);
            }
            p.texto(area(251, 120, 233, 36), desfazer ? "Desfazer" : proximo, 17,
                    desfazer ? h.cor : textoFrio, painelSemana);
            const auto tom = ic::misturarAlfa(h.cor, painelSemana, 4);
            ui::forma::retanguloArredondado(p.g, 496 + p.dx, 111 + p.dy, 126, 43, 9, tom, painelSemana, 1,
                                            ic::misturarAlfa(h.cor, painelSemana, 7));
            p.texto(area(498, 111, 104, 43), "Horários", 17, tinta, tom, TextAlign::Center);
            const float xs[] = {603.f + p.dx, 609.f + p.dx, 603.f + p.dx};
            const float ys[] = {126.f + p.dy, 132.f + p.dy, 138.f + p.dy};
            ui::forma::polilinha(p.g, xs, ys, 3, 2.25f, h.cor, tom);
        }

        struct Botao {
            Rect r;
            std::string texto;
            uint16_t cor, letras;
            bool ativo;
            void desenhar(Pintor& p) const {
                p.caixa(r, 13, cor, fundo, cor == painel);
                const bool icone = r.w > 200 && (texto == "Marcar feito" || texto == "Pular hoje" || texto == "Desfazer");
                if (!icone) {
                    p.texto(r, texto, r.w > 200 ? 21 : 17, letras, cor, TextAlign::Center);
                    return;
                }
                const int w = ui::sans::width(texto, ui::sans::font(21)), x = r.x + (r.w - w - 30) / 2, y = r.y + r.h / 2;
                if (texto == "Marcar feito")
                    ic::visto(p.g, x + 10, y, 10, letras, cor);
                else if (texto == "Desfazer")
                    ic::desfazer(p.g, x + 10, y, 10, letras, cor);
                else
                    ic::pular(p.g, x + 10, y, 10, letras, cor);
                p.texto(area(x + 30, r.y, w + 5, r.h), texto, 21, letras, cor);
            }
        };
    } // namespace

    void HabitosMesScreen::mostrarErroRegistro(ui::Context& ui, TempoScreen& tempo, Screen& screen) {
        const bool pendente = tempo.avisoRegistro() == TempoScreen::AvisoRegistro::Pendente;
        const bool cheia = tempo.avisoRegistro() == TempoScreen::AvisoRegistro::FilaCheia;
        const Rect tela = area(0, 0, ui.width(), ui.height());
        const Rect botao = area((tela.w - 144) / 2, tela.h / 2 + 24, 144, 48);
        pintar(ui, tela, static_cast<uint32_t>(tempo.avisoRegistro()), [&](Pintor& p) {
            p.texto(area(3, tela.h / 2 - 65, tela.w - 6, 38), pendente ? "Registro pendente" : cheia ? "Fila cheia" : "Registro não salvo",
                    17, tinta, fundo, TextAlign::Center);
            p.texto(area(3, tela.h / 2 - 22, tela.w - 6, 32), cheia ? "Sincronize o TickTick" : "Confira o cartão SD", 15, mudo, fundo, TextAlign::Center);
            p.caixa(botao, 13, painel, fundo);
            p.texto(botao, "Voltar", 17, lilas, painel, TextAlign::Center);
        });
        if (ui.firmTap(botao)) {
            if (pendente) screen = Screen::Home;
            else tempo.fecharAvisoRegistro();
            ui.invalidate();
        }
    }

    void HabitosMesScreen::abrirAviso(const tempo::Aviso& aviso, bool confirmarDose) {
        *this = {};
        vista_ = Vista::Detalhe;
        selecionado_ = aviso.habitoId;
        horario_ = aviso.minuto;
        aviso_ = aviso;
        diaConfirmacao_ = confirmarDose ? aviso.stamp : 0;
    }

    void HabitosMesScreen::back(Screen& screen) {
        if (vista_ == Vista::Colmeia) {
            screen = Screen::Home;
            return;
        }
        vista_ = vista_ == Vista::Cartoes || detalheDaColmeia_ ? Vista::Colmeia : Vista::Cartoes;
        detalheDaColmeia_ = false;
        aviso_.reset();
        mesDetalhe_.reset();
        selecionado_.clear();
        cartoesExibidos_.clear();
        cartaoTocado_.clear();
        diaConfirmacao_ = 0;
        arrastando_ = moveu_ = false;
    }

    void HabitosMesScreen::gestoDePagina(ui::Context& ui, Rect zona, Eixo eixo, int& pagina, int paginas) {
        const auto* t = ui.touch();
        if (!t) return;
        if (ui::hasTouch(*t, ui::TouchStart)) {
            arrastando_ = ui::contains(zona, t->x, t->y);
            toqueX_ = t->x;
            toqueY_ = t->y;
            moveu_ = false;
            // O dedo tocou o quadro anterior, mesmo se a sincronização reordenar os itens agora.
            cartaoTocado_.clear();
            mesTocado_ = 0;
            checkTocado_.reset();
            acaoSemanalTocada_ = acaoSemanalExibida_;
            for (const auto& alvo : cartoesExibidos_) {
                if (!ui::contains(alvo.area, t->x, t->y)) continue;
                cartaoTocado_ = alvo.id;
                mesTocado_ = alvo.mes;
                checkTocado_ = alvo.check;
                break;
            }
        }
        if (ui::hasTouch(*t, ui::TouchCancel)) {
            arrastando_ = false;
            moveu_ = true;
        }
        if (!arrastando_) return;
        const int dx = t->x - toqueX_, dy = t->y - toqueY_;
        moveu_ |= std::abs(dx) > 10 || std::abs(dy) > 10;
        if (!ui::hasTouch(*t, ui::TouchRelease)) return;
        arrastando_ = false;
        const bool horizontal = std::abs(dx) > std::abs(dy);
        const int deslocamento = horizontal ? dx : dy;
        if (eixo != Eixo::Ambos && horizontal != (eixo == Eixo::Horizontal)) return;
        if (std::abs(deslocamento) > 32)
            pagina = std::clamp(pagina + (deslocamento < 0 ? 1 : -1), 0, paginas - 1);
    }

    void HabitosMesScreen::desenharColmeia(ui::Context& ui, Screen& screen, TempoScreen& tempo, const tempo::Data& hoje,
                                          int minuto, const HabitosInfo& info) {
        const bool pe = ui.width() < ui.height();
        const Rect tela = area(0, 0, ui.width(), ui.height());
        const Rect voltar = area(0, 0, 44, 36), historico = area(tela.w - 102, 0, 102, 36);
        const auto& habitos = tempo.listaHabitos().habitos;
        const int paginas = std::max(1, (int(habitos.size()) + porColmeia - 1) / porColmeia);
        paginaColmeia_ = std::clamp(paginaColmeia_, 0, paginas - 1);
        gestoDePagina(ui, tela, pe ? Eixo::Vertical : Eixo::Horizontal, paginaColmeia_, paginas);
        const int inicio = paginaColmeia_ * porColmeia;
        const int quantidade = std::min(porColmeia, int(habitos.size()) - inicio);
        const auto ant = pe ? area(6, tela.h - 48, 50, 44) : area(6, 66, 50, 48);
        const auto prox = pe ? area(tela.w - 56, tela.h - 48, 50, 44) : area(tela.w - 56, 66, 50, 48);
        const auto vazio = info.sincronizando ? "Sincronizando hábitos…" :
                           !info.erroSync.empty() ? "Falha na sincronização" : "Nenhum hábito";
        auto sig = ui::Context::combine(paginaColmeia_, habitos.size());
        if (!quantidade) sig = hash(vazio, sig);
        for (int i = 0; i < quantidade; ++i) {
            const auto& h = habitos[inicio + i];
            sig = hash(h.color, hash(h.iconRes, hash(h.name, hash(h.id, sig))));
        }
        if (ui.redraw(tela, sig, true)) {
            struct Bolha { icons::emoji::Id emoji; colmeia::Paleta cores; };
            std::array<Bolha, porColmeia> bolhas{};
            for (int i = 0; i < quantidade; ++i) {
                const auto& h = habitos[inicio + i];
                const auto icone = tempo::iconeDoHabito(tempo::detectarTipo(h.name), h.name, h.iconRes);
                const auto emoji = emojiDaColmeia(h.name, h.iconRes, icone);
                bolhas[i] = {emoji, colmeia::paleta(emoji, tempo::corDoHabito(h.color))};
            }
            constexpr auto base = rgb565(20, 18, 26);
            pintarArea(ui, tela, [&](Pintor& p) {
                p.texto(area(5, 0, 24, 34), "‹", 21, mudo, base, TextAlign::Center);
                p.texto(area(historico.x, 0, 87, 34), "Histórico", 14, mudo, base, TextAlign::Right);
                if (!quantidade) p.texto(tela, vazio, pe ? 15 : 17, mudo, base, TextAlign::Center);
                for (int i = 0; i < quantidade; ++i) {
                    const auto r = celulaColmeia(i, quantidade, pe);
                    const int x = r.x + r.w / 2, y = r.y + r.h / 2;
                    colmeia::desenharDisco(p.g, x + p.dx, y + p.dy, bolhas[i].emoji, bolhas[i].cores, base);
                }
                if (paginas > 1) {
                    const auto seta = [&](Rect r, bool avancar) {
                        if (pe) ic::phosphor(p.g, avancar ? icons::phosphor::Id::CaretDown : icons::phosphor::Id::CaretUp,
                                             r.x + r.w / 2, r.y + r.h / 2, 16, lilas, base);
                        else p.texto(r, avancar ? "›" : "‹", 21, lilas, base, TextAlign::Center);
                    };
                    if (paginaColmeia_ > 0) seta(ant, false);
                    if (paginaColmeia_ + 1 < paginas) seta(prox, true);
                    const auto posicao = std::to_string(paginaColmeia_ + 1) + " / " + std::to_string(paginas);
                    p.texto(pe ? area(56, ant.y, 60, ant.h) : area(tela.w - 73, tela.h - 28, 60, 24),
                            posicao, 13, mudo, base, TextAlign::Center);
                }
            }, base);
        }
        if (ui.firmTap(voltar) && !moveu_) { back(screen); return; }
        if (ui.firmTap(historico) && !moveu_) {
            vista_ = Vista::Cartoes;
            modo_ = Modo::Mes;
            mes_ = tempo::chaveMes(hoje);
            pagina_ = 0;
            cartoesExibidos_.clear();
            return;
        }
        if (paginas > 1) {
            if (ui.firmTap(ant, paginaColmeia_ > 0) && !moveu_) { --paginaColmeia_; return; }
            if (ui.firmTap(prox, paginaColmeia_ + 1 < paginas) && !moveu_) { ++paginaColmeia_; return; }
        }
        cartoesExibidos_.resize(quantidade);
        for (int i = 0; i < quantidade; ++i) {
            const auto& h = habitos[inicio + i];
            const auto r = celulaColmeia(i, quantidade, pe);
            cartoesExibidos_[i] = {r, h.id};
            if (!ui.firmTap(r) || moveu_ || cartaoTocado_ != h.id || !ui::contains(r, toqueX_, toqueY_) ||
                !ui::contains(r, ui.touch()->x, ui.touch()->y)) continue;
            selecionado_ = h.id;
            vista_ = Vista::Detalhe;
            detalheDaColmeia_ = true;
            modo_ = Modo::Mes;
            mes_ = tempo::chaveMes(hoje);
            mesDetalhe_.reset();
            diaConfirmacao_ = 0;
            desfazer_ = adiou_ = false;
            horario_.reset();
            ordinal_.reset();
            const auto& e = tempo.estadoTempo();
            if (e.dia.data == hoje) {
                if (const auto idx = ocorrenciaParaCheck(e, h.id, minuto)) {
                    horario_ = e.dia.ocorrencias[*idx].minuto;
                    ordinal_ = e.dia.ocorrencias[*idx].indice;
                }
            }
            cartoesExibidos_.clear();
            return;
        }
    }

    std::string_view HabitosMesScreen::statusDoMes(int chave) const {
        const int distancia = mesCache_ - chave;
        if (proximoDiaExclusivo_ > tempo::diaSerial(tempo::MesHabitos(chave).inicio)) return "Lendo...";
        return distancia >= 0 && distancia < int(mesesIncompletos_.size()) && mesesIncompletos_[distancia]
                   ? "Incompleto" : "";
    }

    std::string_view HabitosMesScreen::carregarHistorico(fs::FS* fs, const tempo::Data& hoje, const tempo::MesHabitos& mes,
                                                        int semanasVisiveis) {
        const int stamp = tempo::stampDe(hoje);
        const auto serial = tempo::diaSerial(hoje);
        const tempo::MesHabitos ancora(mes_);
        const auto primeiroDoMes = tempo::diaSerial(ancora.inicio);
        auto inicio = tempo::diaSerial(mes.inicio);
        if (vista_ == Vista::Cartoes) {
            if (modo_ == Modo::Mes) {
                const tempo::MesHabitos primeiro(std::max(tempo::kAnoMinimoValido * 12, mes_ - 2));
                inicio = tempo::diaSerial(primeiro.inicio);
            }
            if (modo_ == Modo::CincoDias) inicio = serial - 4;
            if (modo_ == Modo::Semanas) inicio = tempo::segundaDaSemana(hoje) - 7 * (semanasVisiveis - 1);
        }
        if (dataCache_ != stamp || mesCache_ != mes_ || fsCache_ != fs) {
            cartoesExibidos_.clear();
            cartaoTocado_.clear();
            dias_.clear();
            erroMaisRecente_.reset();
            mesesIncompletos_.reset();
            dataCache_ = stamp;
            mesCache_ = mes_;
            fsCache_ = fs;
            proximoDiaExclusivo_ = std::min(serial, primeiroDoMes + ancora.dias);
            ++revisaoHistorico_;
        }
        // Lê de trás para a frente. Uma vista mais ampla continua de onde a anterior parou.
        if (proximoDiaExclusivo_ > inicio) {
            const auto dia = --proximoDiaExclusivo_;
            const auto data = tempo::dataDeSerial(dia);
            std::vector<tempo::EventoLog> eventos;
            if (TempoStorage::loadLogDay(*fs, data, eventos)) {
                if (!eventos.empty()) {
                    tempo::incluirDia(dias_, data.dia, int(serial - dia), eventos, mes_ - tempo::chaveMes(data));
                    ++revisaoHistorico_;
                }
            } else if (fs->exists(tempo::caminhoLog(data).c_str())) {
                if (!erroMaisRecente_) erroMaisRecente_ = dia;
                const int distancia = mes_ - tempo::chaveMes(data);
                if (distancia >= 0 && distancia < int(mesesIncompletos_.size())) mesesIncompletos_.set(distancia);
            }
        }
        if (proximoDiaExclusivo_ > inicio) return "Lendo...";
        if (vista_ == Vista::Detalhe) return statusDoMes(tempo::chaveMes(mes.inicio));
        return erroMaisRecente_ && *erroMaisRecente_ >= inicio ? "Incompleto" : "";
    }

    void HabitosMesScreen::draw(ui::Context& ui, uint32_t nowMs, Screen& screen, TempoScreen& tempo, fs::FS* fs,
                                const HabitosInfo& info) {
        if (!tempo.estadoCarregado() && fs) tempo.resumo(fs, nowMs);
        const auto agora = tempo::agora(nowMs);
        const auto& e = tempo.estadoTempo();
        const bool pe = ui.width() < ui.height();
        const Rect tela = area(0, 0, ui.width(), ui.height());
        const bool grade = vista_ == Vista::Cartoes;
        const bool cinco = modo_ == Modo::CincoDias, semanas = modo_ == Modo::Semanas;
        const bool essencial = grade && semanas && tela.w == 640 && tela.h == 172;
        const Rect voltar = area(0, 0, 45, grade ? (pe ? 32 : 35) : 42);
        const int topoGrade = pe ? (modo_ == Modo::Mes ? 140 : 104) : 36;
        const int topoCorpo = grade ? topoGrade + (cinco ? (pe ? 58 : 36) : 0) : (pe ? 82 : 42);
        const Rect corpo = area(0, topoCorpo, tela.w, tela.h - topoCorpo);
        if (!agora.valida || !fs) {
            fsCache_ = nullptr;
            diaConfirmacao_ = 0;
            pintar(ui, tela, !fs ? 1 : 2, [&](Pintor& p) {
                p.texto(voltar, "‹", 26, mudo, fundo, TextAlign::Center);
                p.texto(corpo, !fs ? "Insira o cartão SD" : "Ajuste o relógio", 17, tinta, fundo, TextAlign::Center);
            });
            if (ui.firmTap(voltar)) screen = Screen::Home;
            return;
        }
        if (vista_ == Vista::Colmeia) {
            desenharColmeia(ui, screen, tempo, agora.data, agora.minutoDoDia, info);
            return;
        }
        std::optional<size_t> indiceAviso;
        if (aviso_) {
            if (vista_ != Vista::AvisoExpirado && tempo::stampDe(agora.data) == aviso_->stamp && e.dia.data == agora.data) {
                for (size_t i = 0; i < e.dia.ocorrencias.size(); ++i) {
                    const auto& oc = e.dia.ocorrencias[i];
                    if (oc.habitoId == selecionado_ && oc.minuto == aviso_->minuto && oc.indice == aviso_->indiceNoDia) {
                        indiceAviso = i;
                        break;
                    }
                }
            }
            if (!indiceAviso) {
                vista_ = Vista::AvisoExpirado;
                diaConfirmacao_ = 0;
                pintar(ui, tela, hash("ocorrencia-indisponivel"), [&](Pintor& p) {
                    p.texto(voltar, "‹", 26, mudo, fundo, TextAlign::Center);
                    p.texto(corpo, "Horário indisponível", 17, tinta, fundo, TextAlign::Center);
                });
                if (ui.firmTap(voltar)) back(screen);
                return;
            }
        }
        const int mesAtual = tempo::chaveMes(agora.data);
        if (mesDetalhe_ && mes_ > mesAtual) {
            back(screen);
            mes_ = mesAtual;
            ui.invalidate();
            return;
        }
        if (!mesDetalhe_ && (!mes_ || (dataCache_ && mes_ == tempo::chaveMes(tempo::dataDeStamp(dataCache_)))))
            mes_ = mesAtual;
        mes_ = std::min(mes_, mesAtual);
        const int mesExibido = mesDetalhe_.value_or(mes_);
        const tempo::MesHabitos mes(mesExibido);
        const int hoje = mesExibido == mesAtual ? agora.data.dia : 32;
        const int semanasVisiveis = essencial ? 5 : tempo::kSemanasHabitos;
        const auto statusHistorico = carregarHistorico(fs, agora.data, mes, semanasVisiveis);
        std::vector<CartaoMes> cards;
        const auto adicionar = [&](const std::string& id, const std::string& nome, tempo::TipoHabito tipo,
                                   const std::string& icone, const std::string& cor) {
            auto it = dias_.find(id);
            cards.push_back({id, nome, tempo::iconeDoHabito(tipo, nome, icone), tom(cor, id),
                             it == dias_.end() ? 0 : mesExibido == mes_ ? it->second.dias
                                         : it->second.diasMesesAnteriores[mes_ - mesExibido - 1],
                             it == dias_.end() ? tempo::DiasRecentes{} : it->second.recentes,
                             emojiDoRecursoTickTick(icone)});
        };
        for (const auto& h : tempo.listaHabitos().habitos)
            adicionar(h.id, tempo::nomeParaTela(h.name), tempo::detectarTipo(h.name), h.iconRes, h.color);
        for (const auto& oc : e.dia.ocorrencias) {
            auto it = std::find_if(cards.begin(), cards.end(), [&](const auto& h) { return h.id == oc.habitoId; });
            if (it == cards.end()) {
                adicionar(oc.habitoId, oc.nome, oc.tipo, oc.iconRes, oc.color);
                it = cards.end() - 1;
            }
            if (hoje != 32 && e.dia.data == agora.data && oc.feita) {
                it->dias |= tempo::bitDia(hoje);
                it->recentes.set(0);
            }
        }
        const int diasNoPeriodo = (semanasVisiveis - 1) * 7 + tempo::diaDaSemana(agora.data) + 1;
        for (const auto& [id, hist] : dias_) {
            if (!cinco && !semanas && !hist.dias && !hist.diasMesesAnteriores[0] && !hist.diasMesesAnteriores[1]) continue;
            if (cinco && (hist.recentes & tempo::DiasRecentes{0b11111}).none()) continue;
            if (essencial && (hist.recentes << (hist.recentes.size() - diasNoPeriodo)).none()) continue;
            if (std::none_of(cards.begin(), cards.end(), [&](const auto& h) { return h.id == id; }))
                adicionar(id, hist.nome.empty() ? "Hábito arquivado" : hist.nome, tempo::detectarTipo(hist.nome), {}, {});
        }
        auto escolhido = std::find_if(cards.begin(), cards.end(), [&](const auto& h) { return h.id == selecionado_; });
        if (vista_ == Vista::Detalhe && escolhido == cards.end()) {
            back(screen);
            ui.invalidate();
            return;
        }
        const int porPagina = cinco ? 2 : 1;
        const int paginas = std::max(1, (int(cards.size()) + porPagina - 1) / porPagina);
        pagina_ = std::clamp(pagina_, 0, paginas - 1);
        if (grade) {
            const auto eixo = cinco ? Eixo::Vertical : pe ? Eixo::Ambos : Eixo::Horizontal;
            gestoDePagina(ui, corpo, eixo, pagina_, paginas);
        }
        const int alturaLinhaCinco = pe ? 145 : (corpo.h - 4) / 2;
        const int linhasCinco = std::clamp(int(cards.size()) - pagina_ * porPagina, 0, 2);
        const Rect caixaCinco = area(4, topoGrade, tela.w - 8, topoCorpo - topoGrade + linhasCinco * alturaLinhaCinco);
        const bool detalhe = vista_ == Vista::Detalhe, seletor = vista_ == Vista::Meses;
        const bool diaAcertado = e.dia.data == agora.data && hoje != 32;
        std::optional<size_t> idx = indiceAviso;
        if (!aviso_ && detalhe && diaAcertado) {
            if (ordinal_) {
                for (size_t i = 0; i < e.dia.ocorrencias.size(); ++i) {
                    const auto& oc = e.dia.ocorrencias[i];
                    if (oc.habitoId == escolhido->id && oc.indice == *ordinal_ && oc.minuto == horario_) {
                        idx = i;
                        break;
                    }
                }
            } else idx = tempo::horarioDoCartao(e, escolhido->id, agora.minutoDoDia, horario_);
        }
        const auto regra = idx ? tempo::montarCartao(e, agora.minutoDoDia, idx) : tempo::Cartao{};
        const bool med = idx && ocorrenciaExigeConfirmacao(e.dia.ocorrencias[*idx]);
        const int stamp = tempo::stampDe(agora.data);
        if (!med || !regra.podeFeito || diaConfirmacao_ != stamp || horario_ != e.dia.ocorrencias[*idx].minuto)
            diaConfirmacao_ = 0;
        desfazer_ &= tempo::desfazerDisponivel(nowMs, marcouMs_) && tempo.podeDesfazerHabito();
        adiou_ &= nowMs - adiouMs_ < 6000;
        const Rect dataBotao = area(47, 6, 84, 22);
        const Rect toqueMes = area(46, 0, 90, pe ? 32 : 35);
        const Rect anterior = pe ? (grade ? area(4, 68, 48, 36) : area(8, 42, 60, 38)) : area(510, 0, 48, grade ? 35 : 42);
        const Rect seguinte = pe ? (grade ? area(120, 68, 48, 36) : area(104, 42, 60, 38)) : area(592, 0, 48, grade ? 35 : 42);
        const Rect faixaHora = pe ? area(4, 44, 164, 36) : area(277, 0, 200, 42);
        std::string titulo = detalhe ? escolhido->nome : seletor ? "Meses" :
                             modo_ == Modo::Mes && !cards.empty() ? cards[pagina_].nome : "Hábitos";
        std::string periodo = std::string(curtos[mes.inicio.mes - 1]) + " " + std::to_string(mes.inicio.ano);
        if (grade && (cinco || semanas)) {
            const auto inicio = tempo::dataDeSerial(tempo::diaSerial(agora.data) - 4);
            periodo = cinco ? std::to_string(inicio.dia) + (inicio.mes != agora.data.mes ? std::string(" ") + curtos[inicio.mes - 1] : "") + "–" : "";
            periodo += std::to_string(agora.data.dia) + " " + curtos[agora.data.mes - 1];
        }
        const bool varios = !aviso_ && idx && e.dia.ocorrencias[*idx].total > 1;
        std::string rotuloHora = idx ? hora(e.dia.ocorrencias[*idx].minuto) + (varios ? "  ›" : "") : "";
        if (varios && e.dia.ocorrencias[*idx].minuto < 0) {
            const auto& oc = e.dia.ocorrencias[*idx];
            rotuloHora = "Registro " + std::to_string(oc.indice + 1) + " de " + std::to_string(oc.total) + "  ›";
        }
        const std::string sync = info.sincronizando ? "Sincronizando" : (!info.erroSync.empty() ? "Erro de sync" : "");
        const std::string_view avisoTopo = sync.empty() && (cinco || semanas) ? statusHistorico : std::string_view(sync);
        uint32_t cab = hash(titulo, hash(periodo, hash(sync, hash(rotuloHora))));
        cab = hash(avisoTopo, ui::Context::combine(cab, cards.size()));
        cab = ui::Context::combine(cab, (anoSeletor_ * 64 + pagina_) * 64 + paginas);
        cab = ui::Context::combine(cab, tempo::stampDe(agora.data));
        const Rect topo = area(0, 0, tela.w, corpo.y);
        pintar(ui, topo, cab, [&](Pintor& p) {
            const auto baseTopo = grade && (essencial || cinco) ? fundoSemana : fundo;
            if (grade) p.texto(area(6, 0, 22, 34), "‹", 21, tinta, baseTopo, TextAlign::Center);
            else p.texto(voltar, "‹", 26, mudo, fundo, TextAlign::Center);
            const Rect nome = grade ? area(142, 0, avisoTopo.empty() ? 167 : 75, 35) : area(37, 0, pe ? 132 : (detalhe ? 240 : 110), 40);
            if (detalhe && ui::sans::width(titulo, ui::sans::font(21)) > nome.w) {
                const auto layout = ui.prepareText(nome, titulo, 15, TextAlign::Left, 2);
                ui.drawText(p.g, layout, tinta, p.dx, p.dy, fundo);
            } else if (!(grade && pe) && !essencial) p.texto(nome, titulo, grade ? 17 : 21, tinta, baseTopo);
            if (grade && modo_ == Modo::Mes && pe && !cards.empty()) {
                p.texto(area(5, 104, 162, 35), cards[pagina_].nome, 17, tinta, fundo, TextAlign::Center);
            }
            if (seletor) {
                p.texto(anterior, "‹", 21, anoSeletor_ > tempo::kAnoMinimoValido ? lilas : mudo, fundo, TextAlign::Center);
                p.texto(seguinte, "›", 21, anoSeletor_ < agora.data.ano ? lilas : mudo, fundo, TextAlign::Center);
                p.texto(pe ? area(53, 42, 66, 38) : area(544, 0, 65, 42), std::to_string(anoSeletor_), 15, tinta, fundo,
                        TextAlign::Center);
            } else if (detalhe) {
                p.texto(faixaHora, pe && hoje == 32 ? periodo : rotuloHora, 15, varios ? lilas : mudo, fundo,
                        TextAlign::Center);
                if (!pe)
                    p.texto(area(478, 0, 150, 40),
                            hoje == 32 ? periodo : "Hoje, " + std::to_string(hoje) + " " + curtos[mes.inicio.mes - 1], 15,
                            mudo, fundo, TextAlign::Right);
            } else {
                if (modo_ == Modo::Mes) {
                    p.caixa(dataBotao, 10, chip, fundo);
                    p.texto(area(49, 6, 65, 22), periodo, 13, tinta, chip, TextAlign::Center);
                    ic::phosphor(p.g, icons::phosphor::Id::CaretDown, 120, 17, 12, lilas, chip);
                } else if (essencial) {
                    p.texto(area(41, 0, 74, 35), "Hábitos", 17, tinta, baseTopo);
                    p.texto(area(320, 0, 181, 35), "Últimas 5 semanas", 13, textoFrio, baseTopo, TextAlign::Center);
                } else p.texto(area(47, 0, 100, 34), periodo, 13, mudo, baseTopo);
                const auto primeiraAba = aba(0, pe, essencial), ultimaAba = aba(2, pe, essencial);
                p.caixa(area(primeiraAba.x, primeiraAba.y + 5, ultimaAba.x + ultimaAba.w - primeiraAba.x, 24),
                        12, chip, baseTopo);
                for (int i = 0; i < 3; ++i) {
                    const auto alvo = aba(i, pe, essencial);
                    const auto rotulo = area(alvo.x, alvo.y + 5, alvo.w, 24);
                    const bool ativo = i == static_cast<int>(modo_);
                    const auto base = ativo ? (essencial ? rgb565(62, 68, 77) : rgb565(70, 64, 91)) : chip;
                    if (ativo) p.caixa(area(rotulo.x + 4, rotulo.y + 3, rotulo.w - 8, 18), 9, base, chip);
                    p.texto(rotulo, abas[i], 13, ativo ? tinta : mudo, base, TextAlign::Center);
                }
                if (cinco) {
                    fundoTabelaCinco(p, caixaCinco);
                    cabecalhoCincoDias(p, area(4, topoGrade, tela.w - 8, corpo.y - topoGrade), agora.data, cards.size(), pe);
                }
                if (paginas > 1) {
                    const auto setaPagina = [&](Rect r, bool proxima) {
                        if (cinco) {
                            const auto icone = proxima ? icons::phosphor::Id::CaretDown : icons::phosphor::Id::CaretUp;
                            ic::phosphor(p.g, icone, r.x + r.w / 2, r.y + r.h / 2, 15, lilas, baseTopo);
                        } else p.texto(r, proxima ? "›" : "‹", 21, essencial ? cinzaSemana : lilas, baseTopo, TextAlign::Center);
                    };
                    if (pagina_ > 0) setaPagina(anterior, false);
                    p.texto(pe ? area(52, anterior.y, 68, anterior.h) : area(548, 0, 59, 42),
                            std::to_string(pagina_ + 1) + " de " + std::to_string(paginas), 13, mudo,
                            baseTopo, TextAlign::Center);
                    if (pagina_ + 1 < paginas) setaPagina(seguinte, true);
                }
                if (essencial && !avisoTopo.empty())
                    p.texto(area(281, 0, 38, 35), avisoTopo == "Lendo..." || info.sincronizando ? "…" : "!",
                            13, textoFrio, baseTopo, TextAlign::Center);
                else if (!avisoTopo.empty())
                    p.texto(pe ? area(145, 0, 25, 32) : area(219, 0, 99, 35),
                            pe ? (avisoTopo == "Incompleto" || !info.erroSync.empty() ? "!" : "…") : avisoTopo,
                            13, essencial ? cinzaSemana : lilas, baseTopo, TextAlign::Center);
            }
        }, grade && (essencial || cinco) ? fundoSemana : fundo);
        if (ui.firmTap(voltar)) {
            back(screen);
            return;
        }
        if (seletor) {
            const int colunas = pe ? 2 : 6, passoX = tela.w / colunas, passoY = pe ? 74 : 63;
            if (ui.firmTap(anterior, anoSeletor_ > tempo::kAnoMinimoValido)) --anoSeletor_;
            if (ui.firmTap(seguinte, anoSeletor_ < agora.data.ano)) ++anoSeletor_;
            const auto celula = [&](int i) {
                return area((i % colunas) * passoX + 4, corpo.y + (i / colunas) * passoY + 3, passoX - 8, passoY - 6);
            };
            pintar(ui, corpo, ui::Context::combine(mes_, anoSeletor_ * 12 + mesAtual), [&](Pintor& p) {
                for (int i = 0; i < 12; ++i) {
                    const int chave = anoSeletor_ * 12 + i;
                    const auto bg = chave == mes_ ? lilas : painel;
                    const Rect b = celula(i);
                    p.caixa(b, 12, bg, fundo);
                    p.texto(b, curtos[i], 17,
                            chave == mes_       ? fundo
                            : chave <= mesAtual ? tinta
                                                : mudo,
                            bg, TextAlign::Center);
                }
            });
            for (int i = 0; i < 12; ++i) {
                const int chave = anoSeletor_ * 12 + i;
                if (ui.firmTap(celula(i), chave <= mesAtual)) {
                    mes_ = chave;
                    vista_ = Vista::Cartoes;
                    return;
                }
            }
            return;
        }
        if (!detalhe) {
            for (int i = 0; i < 3; ++i) {
                if (ui.firmTap(aba(i, pe, essencial), i != static_cast<int>(modo_))) {
                    modo_ = static_cast<Modo>(i);
                    if (modo_ != Modo::Mes) mes_ = mesAtual;
                    pagina_ = 0;
                    cartoesExibidos_.clear();
                    cartaoTocado_.clear();
                    return;
                }
            }
            if (ui.firmTap(toqueMes, modo_ == Modo::Mes)) {
                cartoesExibidos_.clear();
                anoSeletor_ = mes.inicio.ano;
                vista_ = Vista::Meses;
                return;
            }
            if (ui.firmTap(anterior, pagina_ > 0)) { --pagina_; return; }
            if (ui.firmTap(seguinte, pagina_ + 1 < paginas)) { ++pagina_; return; }
            if (modo_ == Modo::Mes && !cards.empty()) {
                const auto& h = cards[pagina_];
                const auto historico = dias_.find(h.id);
                const int quantidade = std::min(3, mes_ - tempo::kAnoMinimoValido * 12 + 1);
                const auto retangulo = [&](int pos) {
                    return pe ? area(7, corpo.y + 162 * pos, 158, 155)
                              : area(8 + 210 * pos, corpo.y, 204, 130);
                };
                uint32_t sig = hash(h.id, hash(statusHistorico, hash(h.nome, h.dias)));
                sig = ui::Context::combine(sig, revisaoHistorico_);
                sig = ui::Context::combine(sig, mes_ * 32 + hoje);
                sig = ui::Context::combine(sig, h.assinaturaVisual());
                std::array<std::string_view, 3> estadoDosMeses;
                for (int distancia = 0; distancia < quantidade; ++distancia) {
                    estadoDosMeses[distancia] = statusDoMes(mes_ - distancia);
                    sig = hash(estadoDosMeses[distancia], sig);
                }
                pintar(ui, corpo, sig, [&](Pintor& p) {
                    for (int pos = 0; pos < quantidade; ++pos) {
                        const int distancia = quantidade - 1 - pos;
                        const int chave = mes_ - distancia;
                        const tempo::MesHabitos periodoCartao(chave);
                        const uint32_t dias = distancia == 0 ? h.dias : historico == dias_.end() ? 0
                                                             : historico->second.diasMesesAnteriores[distancia - 1];
                        cartao(p, retangulo(pos), h, periodoCartao, dias, chave == mesAtual ? hoje : 32, pe, estadoDosMeses[distancia]);
                    }
                });
                cartoesExibidos_.resize(quantidade);
                for (int pos = 0; pos < quantidade; ++pos) {
                    const int chave = mes_ - quantidade + 1 + pos;
                    const auto r = retangulo(pos);
                    cartoesExibidos_[pos] = {r, h.id, chave};
                    if (ui.firmTap(r) && !moveu_ && cartaoTocado_ == h.id && mesTocado_ == chave) {
                        selecionado_ = h.id;
                        mesDetalhe_ = chave;
                        horario_.reset();
                        ordinal_.reset();
                        diaConfirmacao_ = 0;
                        cartoesExibidos_.clear();
                        desfazer_ = adiou_ = false;
                        vista_ = Vista::Detalhe;
                        return;
                    }
                }
                return;
            }
            const auto alvoDeRegistro = [&](std::optional<size_t> i) -> std::optional<RegistroHoje> {
                if (!i) return std::nullopt;
                const auto& oc = e.dia.ocorrencias[*i];
                return RegistroHoje{stamp, oc.indice, oc.minuto, ocorrenciaExigeConfirmacao(oc)};
            };
            const auto registrarHoje = [&](const CartaoMes& h, std::optional<size_t> i, const AlvoCartao& exibido) {
                if (!i || !exibido.check || checkTocado_ != exibido.check || cartaoTocado_ != h.id || moveu_) return;
                if (ultimoCheckId_ == h.id && nowMs - ultimoCheckMs_ < 750) return;
                if (exibido.check->confirmar) {
                    selecionado_ = h.id;
                    horario_ = exibido.check->minuto;
                    ordinal_ = exibido.check->ordinal;
                    diaConfirmacao_ = stamp;
                    desfazer_ = adiou_ = false;
                    vista_ = Vista::Detalhe;
                    cartoesExibidos_.clear();
                } else if (tempo.marcarHabito(nowMs, fs, *i)) {
                    ultimoCheckId_ = h.id;
                    ultimoCheckMs_ = nowMs;
                }
            };
            if (essencial && !cards.empty()) {
                const auto& h = cards[pagina_];
                const auto encontrado = dias_.find(h.id);
                const auto* historico = encontrado == dias_.end() ? nullptr : &encontrado->second;
                const auto progresso = diaAcertado ? tempo::progressoHabito(e, h.id) : tempo::ProgressoHabito{};
                const auto check = diaAcertado ? ocorrenciaParaCheck(e, h.id, agora.minutoDoDia) : std::nullopt;
                const auto indice = check || !diaAcertado ? check : proximaOcorrenciaSemana(e, h.id, agora.minutoDoDia);
                const auto* ocorrencia = indice ? &e.dia.ocorrencias[*indice] : nullptr;
                const auto proximo = rotuloProximoRegistro(progresso, ocorrencia, agora.minutoDoDia);
                const auto* ultima = tempo.ultimoHabitoDesfazivel(nowMs);
                const bool undo = diaAcertado && ultima && ultima->habitoId == h.id;
                uint32_t alvo = hash(h.id, stamp);
                if (undo) {
                    alvo = ui::Context::combine(alvo, ultima->indice + 1);
                    alvo = ui::Context::combine(alvo, ultima->minuto + 2);
                }
                acaoSemanalExibida_ = alvo;
                uint32_t sig = hash(proximo, hash(h.nome, alvo));
                sig = ui::Context::combine(sig, revisaoHistorico_);
                sig = ui::Context::combine(sig, check.has_value());
                sig = ui::Context::combine(sig, progresso.total);
                sig = ui::Context::combine(sig, progresso.feitas);
                sig = ui::Context::combine(sig, h.assinaturaVisual());
                pintar(ui, corpo, sig, [&](Pintor& p) {
                    p.caixa(area(5, 36, 630, 132), 11, painelSemana, fundoSemana);
                    p.caixa(area(232, 45, 1, 115), 0, linhaSemana, painelSemana);
                    gradeCincoSemanas(p, agora.data, historico, progresso, h.cor);
                    resumoSemanal(p, h, progresso, proximo, undo, check.has_value());
                }, fundoSemana);
                cartoesExibidos_.resize(1);
                cartoesExibidos_[0] = {corpo, h.id, 0, alvoDeRegistro(check)};
                const bool mesmoCartao = !moveu_ && cartaoTocado_ == h.id;
                const auto toque = [&](Rect r, bool ativo = true) {
                    const bool acionado = ui.firmTap(r, ativo);
                    return acionado && mesmoCartao && ui::contains(r, toqueX_, toqueY_) &&
                           ui::contains(r, ui.touch()->x, ui.touch()->y);
                };
                if (toque(undoSemana, undo) && acaoSemanalTocada_ == alvo) {
                    tempo.desfazerHabito(nowMs, fs);
                    return;
                }
                if (toque(checkSemana, check.has_value())) {
                    registrarHoje(h, check, cartoesExibidos_[0]);
                    return;
                }
                if (toque(botaoHorarios) || toque(nomeSemana)) {
                    selecionado_ = h.id;
                    horario_ = ocorrencia ? std::optional<int>{ocorrencia->minuto} : std::nullopt;
                    ordinal_ = ocorrencia ? std::optional<int>{ocorrencia->indice} : std::nullopt;
                    diaConfirmacao_ = 0;
                    cartoesExibidos_.clear();
                    desfazer_ = adiou_ = false;
                    vista_ = Vista::Detalhe;
                }
                return;
            }
            const auto rectCartao = [&](int i) {
                if (cinco)
                    return area(4, corpo.y + alturaLinhaCinco * (i % porPagina), tela.w - 8, alturaLinhaCinco);
                return pe ? area(5, corpo.y, tela.w - 10, 249) : area(8, corpo.y, tela.w - 16, corpo.h - 5);
            };
            const int inicio = pagina_ * porPagina;
            const int fim = std::min(int(cards.size()), inicio + porPagina);
            uint32_t sig = ui::Context::combine(tempo::stampDe(agora.data), mes_);
            sig = ui::Context::combine(sig, revisaoHistorico_);
            sig = hash(statusHistorico, ui::Context::combine(sig, pagina_ * 65536 + int(cards.size())));
            std::array<DiasDaLinha, 2> diasVisiveis;
            std::array<std::optional<size_t>, 2> checks;
            std::array<tempo::ProgressoHabito, 2> progressos{};
            for (int i = inicio; i < fim; ++i) {
                const auto& h = cards[i];
                sig = hash(h.nome, ui::Context::combine(sig, h.dias));
                sig = ui::Context::combine(sig, h.assinaturaVisual());
                const auto pos = i - inicio;
                if (diaAcertado) {
                    progressos[pos] = tempo::progressoHabito(e, h.id);
                    checks[pos] = ocorrenciaParaCheck(e, h.id, agora.minutoDoDia);
                }
                sig = ui::Context::combine(sig, checks[pos].has_value());
                sig = ui::Context::combine(sig, progressos[pos].total);
                sig = ui::Context::combine(sig, progressos[pos].feitas);
                if (cinco) {
                    const auto it = dias_.find(h.id);
                    auto& dias = diasVisiveis[pos];
                    dias = diasDaLinha(it == dias_.end() ? nullptr : &it->second, progressos[pos]);
                    sig = ui::Context::combine(sig, unsigned(dias.back()));
                }
            }
            pintar(ui, corpo, sig, [&](Pintor& p) {
                if (cinco) fundoTabelaCinco(p, caixaCinco);
                for (int i = inicio; i < fim; ++i) {
                    const Rect r = rectCartao(i);
                    if (r.y + r.h <= corpo.y || r.y >= tela.h) continue;
                    const auto pos = i - inicio;
                    if (cinco) linhaCincoDias(p, r, cards[i], diasVisiveis[pos], pe, checks[pos].has_value());
                    else cartaoSemanas(p, r, cards[i], tempo::diaDaSemana(agora.data), pe,
                                       progressos[pos], checks[pos].has_value());
                }
                if (cards.empty()) {
                    const auto mensagem = statusHistorico == "Lendo..." ? "Lendo histórico..."
                                          : !statusHistorico.empty()   ? "Histórico incompleto"
                                                                       : "Sem hábitos";
                    p.texto(corpo, mensagem, 17, mudo, cinco ? fundoSemana : fundo, TextAlign::Center);
                }
            }, cinco ? fundoSemana : fundo);
            cartoesExibidos_.resize(fim - inicio);
            for (int i = inicio; i < fim; ++i) {
                const auto alvo = ui::intersection(corpo, rectCartao(i));
                const auto pos = i - inicio;
                auto& exibido = cartoesExibidos_[pos];
                exibido = {alvo, cards[i].id, 0, alvoDeRegistro(checks[pos])};
                if (alvo.h > 0 && ui.firmTap(alvo) && !moveu_ && cartaoTocado_ == exibido.id) {
                    const auto r = rectCartao(i);
                    const auto botao = cinco ? alvoHojeCinco(r, pe) : checkDoCartao(r);
                    const auto dentro = [&](Rect zona) {
                        return ui::contains(zona, toqueX_, toqueY_) && ui::contains(zona, ui.touch()->x, ui.touch()->y);
                    };
                    if (dentro(botao)) {
                        registrarHoje(cards[i], checks[pos], exibido);
                        return;
                    }
                    if (cinco) {
                        const auto nome = pe ? area(r.x, r.y, r.w, 74) : area(r.x, r.y, 229, r.h);
                        if (!dentro(nome)) return;
                    } else if (ui::contains(botao, toqueX_, toqueY_) || ui::contains(botao, ui.touch()->x, ui.touch()->y)) return;
                    selecionado_ = cards[i].id;
                    cartoesExibidos_.clear();
                    horario_.reset();
                    ordinal_.reset();
                    desfazer_ = adiou_ = false;
                    vista_ = Vista::Detalhe;
                    return;
                }
            }
            return;
        }

        const auto& h = *escolhido;
        if (varios && ui.firmTap(faixaHora)) {
            for (size_t n = 1; n <= e.dia.ocorrencias.size(); ++n) {
                const auto& oc = e.dia.ocorrencias[(*idx + n) % e.dia.ocorrencias.size()];
                if (oc.habitoId == h.id) {
                    horario_ = oc.minuto;
                    ordinal_ = oc.indice;
                    break;
                }
            }
            desfazer_ = adiou_ = false;
            diaConfirmacao_ = 0;
            return;
        }
        const bool feito = idx && e.dia.ocorrencias[*idx].feita;
        std::string principal = hoje == 32                                ? "Histórico"
                                : !idx                                    ? "Sem horário hoje"
                                : feito                                   ? "Feito hoje"
                                : regra.modo == tempo::ModoCartao::Pulado ? "Pulado hoje"
                                : regra.podeFeito
                                    ? (med ? (diaConfirmacao_ ? "Sim, tomei agora" : "Registrar dose") : "Marcar feito")
                                : regra.modo == tempo::ModoCartao::Proximo ? "Ainda cedo"
                                                                           : "Fora da janela";
        std::string secundaria = diaConfirmacao_ ? "Cancelar"
                                 : desfazer_     ? "Desfazer"
                                 : med           ? (adiou_ ? "Lembrete adiado" : "Adiar 15 min")
                                 : varios        ? (horario_ < 0 ? "Pular registro" : "Pular horário")
                                                 : "Pular hoje";
        const bool podeMarcar = idx && regra.podeFeito && !desfazer_;
        const bool podeSec = desfazer_ || (idx && (med ? regra.podeFeito : regra.podePular));
        const Rect quadro = pe ? area(7, 96, 158, 235) : area(8, 42, 301, 125);
        const Botao prim{pe ? area(7, 429, 158, 78) : area(317, 42, 315, 61), principal, podeMarcar ? h.cor : painel,
                         podeMarcar ? fundo : mudo, podeMarcar};
        const Botao sec{pe ? area(7, 519, 158, 65) : area(317, 110, 315, 57), secundaria, painel, tinta, podeSec};
        uint32_t sig = hash(statusHistorico, hash(principal, hash(secundaria, hash(h.nome, h.dias))));
        sig = ui::Context::combine(sig, tempo::stampDe(agora.data));
        sig = ui::Context::combine(sig, mesExibido * 16 + sec.ativo * 2 + prim.ativo);
        sig = ui::Context::combine(sig, h.assinaturaVisual());
        pintar(ui, corpo, sig, [&](Pintor& p) {
            p.caixa(quadro, 13, painel, fundo, true);
            int x = quadro.x, y = quadro.y;
            badge(p, h, x + 10, y + 8);
            p.texto(area(x + 46, y + 6, pe ? 104 : 116, 32), meses[mes.inicio.mes - 1], 17, tinta, painel);
            calendario(p, mes, h, h.dias, hoje, pe ? x + 13 : x + 145, pe ? y + 65 : y + 30, pe ? 20 : 19, pe ? 84 : 88, 11);
            if (statusHistorico.empty()) {
                p.texto(area(x + 15, y + (pe ? 147 : 50), 100, 39), std::to_string(std::popcount(h.dias)), 28, h.cor,
                        painel);
                p.texto(area(x + 15, y + (pe ? 188 : 92), 115, 24), diasFeitos(h.dias), 15, mudo, painel);
            } else
                p.texto(area(x + 15, y + (pe ? 147 : 65), 115, 30), statusHistorico, 15, mudo, painel);
            prim.desenhar(p);
            if (sec.ativo) sec.desenhar(p);
        });
        // A sincronização, a virada do dia ou o fim do Desfazer podem mudar a ação enquanto o dedo está apoiado.
        uint32_t acao = hash(principal, hash(secundaria, hash(h.id, stamp)));
        if (idx) {
            acao = ui::Context::combine(acao, e.dia.ocorrencias[*idx].minuto + 2);
            acao = ui::Context::combine(acao, e.dia.ocorrencias[*idx].indice + 1);
        }
        if (const auto* t = ui.touch(); t && ui::hasTouch(*t, ui::TouchStart)) toqueAcao_ = acao;
        if (ui.firmTap(prim.r, prim.ativo) && toqueAcao_ == acao) {
            horario_ = e.dia.ocorrencias[*idx].minuto;
            ordinal_ = e.dia.ocorrencias[*idx].indice;
            if (med && !diaConfirmacao_) {
                diaConfirmacao_ = stamp;
                return;
            }
            diaConfirmacao_ = 0;
            if (tempo.marcarHabito(nowMs, fs, *idx)) {
                marcouMs_ = nowMs;
                desfazer_ = true;
            }
        } else if (ui.firmTap(sec.r, sec.ativo) && toqueAcao_ == acao) {
            if (diaConfirmacao_)
                diaConfirmacao_ = 0;
            else if (desfazer_) {
                tempo.desfazerHabito(nowMs, fs);
                desfazer_ = false;
            } else if (med) {
                tempo.adiarHabito(nowMs, *idx);
                adiouMs_ = nowMs;
                adiou_ = true;
            } else {
                horario_ = e.dia.ocorrencias[*idx].minuto;
                if (tempo.pularHabito(nowMs, fs, *idx)) {
                    marcouMs_ = nowMs;
                    desfazer_ = true;
                }
            }
        }
    }
} // namespace screens
