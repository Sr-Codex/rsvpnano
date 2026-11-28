#include "ui/screens/HabitosColmeiaIcones.h"

namespace screens {
    namespace {
        using icons::emoji::Id;
        using tempo::IconeHabito;

        struct Entrada {
            std::string_view texto;
            Id id;
        };

        constexpr Entrada glifos[] = {
            {"💧", Id::Droplet}, {"🎯", Id::Bullseye}, {"👟", Id::Shoe}, {"🏃", Id::Shoe},
            {"🧘", Id::Meditation}, {"🏋", Id::Barbell}, {"💪", Id::Barbell}, {"☕", Id::Coffee},
            {"💻", Id::Laptop}, {"🔬", Id::Microscope}, {"📖", Id::Book}, {"📚", Id::Book},
            {"🪥", Id::Toothbrush}, {"🦷", Id::Toothbrush}, {"💊", Id::Pill}, {"🍽", Id::Meal},
            {"🍴", Id::Meal}, {"☀", Id::Sun}, {"🧠", Id::Brain}, {"📅", Id::Calendar},
            {"🚫", Id::Prohibited}, {"✅", Id::Check}, {"🌱", Id::Seedling},
        };

        std::optional<Id> primeiroGlifo(std::string_view texto) {
            std::optional<Id> id;
            size_t primeiro = std::string_view::npos;
            for (const auto& entrada : glifos) {
                const auto pos = texto.find(entrada.texto);
                if (pos < primeiro) {
                    primeiro = pos;
                    id = entrada.id;
                }
            }
            return id;
        }

        Id emojiDaCategoria(IconeHabito icone) {
            switch (icone) {
            case IconeHabito::Haltere: return Id::Barbell;
            case IconeHabito::Frasco: return Id::Bottle;
            case IconeHabito::Capsula: return Id::Pill;
            case IconeHabito::Talher: return Id::Meal;
            case IconeHabito::Dente: return Id::Toothbrush;
            case IconeHabito::Xicara: return Id::Coffee;
            case IconeHabito::Gota: return Id::Droplet;
            case IconeHabito::Lotus: return Id::Meditation;
            case IconeHabito::Livro: return Id::Book;
            case IconeHabito::Cerebro: return Id::Brain;
            case IconeHabito::Plano: return Id::Calendar;
            case IconeHabito::Proibido: return Id::Prohibited;
            case IconeHabito::Sol: return Id::Sun;
            case IconeHabito::CheckDiario: return Id::Check;
            case IconeHabito::Generico: return Id::Unknown;
            }
            return Id::Unknown;
        }
    }

    std::optional<icons::emoji::Id> emojiDoRecursoTickTick(std::string_view iconRes) {
        // U+FE0F pode acompanhar um emoji textual sem alterar o símbolo escolhido.
        if (iconRes.starts_with("txt_") && iconRes.ends_with("\xEF\xB8\x8F")) iconRes.remove_suffix(3);
        static constexpr Entrada recursos[] = {
            {"habit_reading", Id::ClosedNotebook}, {"habit_meditating", Id::PinkLotus},
            {"habit_stay_positive", Id::PositivePerson}, {"habit_plan", Id::PlanCalendar},
            {"habit_quit_snacks", Id::NoSnacks}, {"habit_daily_check_in", Id::DailySmile},
            {"txt_☕", Id::Coffee}, {"txt_🚫", Id::Prohibited},
        };
        for (const auto& entrada : recursos)
            if (iconRes == entrada.texto) return entrada.id;
        return std::nullopt;
    }

    icons::emoji::Id emojiDaColmeia(std::string_view nome, std::string_view iconRes, tempo::IconeHabito icone) {
        if (const auto id = emojiDoRecursoTickTick(iconRes)) return *id;
        if (iconRes.starts_with("txt_")) {
            if (const auto id = primeiroGlifo(iconRes.substr(4))) return *id;
        }
        // O recurso escolhido no TickTick prevalece mesmo se vários hábitos o repetirem.
        static constexpr Entrada recursos[] = {
            {"habit_focus", Id::Bullseye}, {"habit_work", Id::Laptop}, {"habit_laptop", Id::Laptop},
            {"habit_run", Id::Shoe}, {"habit_running", Id::Shoe}, {"habit_study", Id::Microscope},
            {"habit_coffee", Id::Coffee},
        };
        for (const auto& entrada : recursos)
            if (iconRes == entrada.texto) return entrada.id;

        if (!iconRes.empty()) {
            return emojiDaCategoria(tempo::iconeDoHabito(tempo::TipoHabito::Geral, {}, iconRes));
        }
        if (const auto id = primeiroGlifo(nome)) return *id;
        const std::string n = tempo::normalizarNome(nome);
        if (n == "corre" || n == "run" || n.find("corrid") != n.npos || n.find("correr") != n.npos ||
            n.find("caminha") != n.npos) return Id::Shoe;
        if (n == "study" || n.find("estud") != n.npos) return Id::Microscope;
        if (n == "deepwork" || n.find("deep work") != n.npos || n.find("trabalho profundo") != n.npos) return Id::Laptop;
        if (n == "foco" || n.starts_with("foco ")) return Id::Bullseye;
        if (n == "cafe" || n.find("cafeina") != n.npos) return Id::Coffee;
        return emojiDaCategoria(icone);
    }
}
