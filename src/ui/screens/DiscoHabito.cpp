#include "ui/screens/DiscoHabito.h"

#include <algorithm>
#include <cmath>
#include <Arduino_GFX_Library.h>
#include "ui/icons/ColmeiaPhosphor.generated.h"

namespace screens::colmeia {
    namespace {
        using ui::anel::Rgb;
        using icons::emoji::Id;
        using namespace icons::colmeia;

        // Anel::para565 usa passos de 8/4/8. Mapeia o sRGB inteiro para esses 32/64/32 níveis.
        constexpr Rgb rgb(uint32_t valor) {
            return {((valor >> 16) & 255) * (248.f / 255), ((valor >> 8) & 255) * (252.f / 255),
                    (valor & 255) * (248.f / 255)};
        }

        constexpr Paleta aqua{rgb(0x66F1D6), rgb(0x12B8AB), rgb(0x07372F)};
        constexpr Paleta violeta{rgb(0xAD89FF), rgb(0x7150CC), rgb(0xFFFFFF)};
        constexpr Paleta coral{rgb(0xFF977D), rgb(0xF46160), rgb(0x441920)};
        constexpr Paleta azul{rgb(0x208DFC), rgb(0x0852C6), rgb(0xFFFFFF)};
        constexpr Paleta rosa{rgb(0xFF9BE4), rgb(0xEC58A9), rgb(0x421331)};
        constexpr Paleta cafe{rgb(0xF0BC8F), rgb(0xCC8960), rgb(0x351C17)};
        constexpr Paleta carmim{rgb(0xFA5265), rgb(0xC51E3E), rgb(0xFFFFFF)};
        constexpr Paleta verde{rgb(0xA2F568), rgb(0x54D345), rgb(0x103412)};
        constexpr Paleta neutra{rgb(0x8495A6), rgb(0x546879), rgb(0xFFFFFF)};

        Rgb mistura(const Rgb& a, const Rgb& b, float t) {
            return {a.r + t * (b.r - a.r), a.g + t * (b.g - a.g), a.b + t * (b.b - a.b)};
        }

        float luminancia(const Rgb& cor) {
            const auto linear = [](float canal) {
                return canal <= .04045f ? canal / 12.92f : std::pow((canal + .055f) / 1.055f, 2.4f);
            };
            return .2126f * linear(cor.r / 248.f) + .7152f * linear(cor.g / 252.f) + .0722f * linear(cor.b / 248.f);
        }

        int alfa(const uint8_t* mascara, int lado, int x, int y) {
            const auto par = mascara[(y * lado + x) / 2];
            return (x & 1) ? par & 15 : par >> 4;
        }
    }

    Paleta paleta(icons::emoji::Id simbolo, int32_t corTickTick) {
        if (corTickTick >= 0) {
            switch (corTickTick) {
            case 0xA0EFED: return aqua;
            case 0x6E81ED: return violeta;
            case 0xFF8585: return coral;
            case 0x7BC4FA: return azul;
            case 0xF18BEC: return rosa;
            case 0x97E38B: return verde;
            }
            const auto cor = rgb(corTickTick);
            const auto clara = mistura(cor, rgb(0xFFFFFF), 0.18f);
            const auto escura = mistura(cor, rgb(0x000000), 0.16f);
            constexpr auto tintaEscura = rgb(0x11151B);
            // Escolhe a tinta pelo pior contraste que terá nas duas pontas do disco.
            const float contrasteBranco = 1.05f / (luminancia(clara) + .05f);
            const float contrasteEscuro = (luminancia(escura) + .05f) / (luminancia(tintaEscura) + .05f);
            return {clara, escura, contrasteEscuro > contrasteBranco ? tintaEscura : rgb(0xFFFFFF)};
        }
        switch (simbolo) {
        case Id::Coffee: return cafe;
        case Id::Prohibited: return carmim;
        case Id::ClosedNotebook: case Id::Book: return aqua;
        case Id::Meditation: case Id::PinkLotus: return violeta;
        case Id::PositivePerson: case Id::Brain: return coral;
        case Id::Calendar: case Id::PlanCalendar: case Id::Droplet: return azul;
        case Id::NoSnacks: return rosa;
        case Id::DailySmile: case Id::Check: case Id::Seedling: return verde;
        default: return neutra;
        }
    }

    void desenharDisco(Arduino_GFX& g, int cx, int cy, icons::emoji::Id simbolo, const Paleta& cores, uint16_t fundo) {
        const auto* glifo = icons::colmeia::glifo(simbolo);
        const int esquerda = cx - kLado / 2, topo = cy - kLado / 2;
        constexpr int margem = (kLado - kLadoGlifo) / 2;
        const Rgb sob{float((fundo >> 11) * 8), float(((fundo >> 5) & 63) * 4), float((fundo & 31) * 8)};
        // Projeção no eixo do degradê do mockup, de (28%, 0%) até (66%, 100%) no disco.
        constexpr float direcaoX = .66f - .28f, diametro = 47.5f;
        constexpr float inverso = 1.f / (diametro * (1.f + direcaoX * direcaoX));
        const int fimY = std::min(kLado, int(g.height()) - topo);
        const int fimX = std::min(kLado, int(g.width()) - esquerda);
        for (int y = std::max(0, -topo); y < fimY; ++y) {
            for (int x = std::max(0, -esquerda); x < fimX; ++x) {
                const int cobertura = alfa(kDisco, kLado, x, y);
                if (!cobertura) continue;
                const float t = std::clamp(((x + .25f - .28f * diametro) * direcaoX + y + .25f) * inverso, 0.f, 1.f);
                Rgb cor = mistura(cores.topo, cores.base, t);
                const int gx = x - margem, gy = y - margem;
                if (gx >= 0 && gx < kLadoGlifo && gy >= 0 && gy < kLadoGlifo)
                    cor = mistura(cor, cores.tinta, alfa(glifo, kLadoGlifo, gx, gy) / 15.f);
                if (cobertura < 15) cor = mistura(sob, cor, cobertura / 15.f);
                g.drawPixel(esquerda + x, topo + y, ui::anel::Anel::para565(cor, x, y));
            }
        }
    }
}
