#include "Simulations/Pret.h"
#include "Simulations/Invest.h"
#include "Simulations/InvestAndPret.h"
#include "WindowUtils/CreateWindow.h"
/*
int main()
{
    //InvestAndPret::InvestWithPret();
    //Invest::DoAllInvest();
    //Pret::DoAllPret();
    //Pret::DoAllPretWithDefered();

    CreateWindow::Start();

    return 0;
}*/

#include <iomanip>
#include <iostream>
#include <chrono>
#include <ctime>
#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "imgui.h"
#include "WindowUtils/imguiCustom.h"
#include "imgui_internal.h"
#include "WindowUtils/FormatNumber.h"

static void HelpMarker(const char* desc)
{
    ImGui::TextDisabled("(?)");
    if (ImGui::BeginItemTooltip())
    {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
        ImGui::TextUnformatted(desc);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

namespace
{
    constexpr double SecondsPerMinute = 60.0;
    constexpr double SecondsPerHour = 60.0 * SecondsPerMinute;
    constexpr double SecondsPerDay = 24.0 * SecondsPerHour;
    constexpr double SecondsPerWeek = 7.0 * SecondsPerDay;
    constexpr double SecondsPerMonth = 30.0 * SecondsPerDay;
    constexpr double SecondsPerYear = 365.0 * SecondsPerDay;
    constexpr double MaxDurationSeconds =
        static_cast<double>(std::numeric_limits<long long>::max() / 2) * SecondsPerYear;

    struct DurationParts
    {
        double years;
        double months;
        double weeks;
        double days;
        double hours;
        double minutes;
        double seconds;
    };

    DurationParts SplitDuration(double totalSeconds)
    {
        long double remaining = std::clamp(
            static_cast<long double>(totalSeconds),
            0.0L,
            static_cast<long double>(MaxDurationSeconds));

        DurationParts parts{};
        parts.years = static_cast<double>(std::floor(remaining / SecondsPerYear));
        remaining = std::fmod(remaining, SecondsPerYear);
        parts.months = static_cast<double>(std::floor(remaining / SecondsPerMonth));
        remaining = std::fmod(remaining, SecondsPerMonth);
        parts.weeks = static_cast<double>(std::floor(remaining / SecondsPerWeek));
        remaining = std::fmod(remaining, SecondsPerWeek);
        parts.days = static_cast<double>(std::floor(remaining / SecondsPerDay));
        remaining = std::fmod(remaining, SecondsPerDay);
        parts.hours = static_cast<double>(std::floor(remaining / SecondsPerHour));
        remaining = std::fmod(remaining, SecondsPerHour);
        parts.minutes = static_cast<double>(std::floor(remaining / SecondsPerMinute));
        parts.seconds = static_cast<double>(std::fmod(remaining, SecondsPerMinute));
        return parts;
    }

    double JoinDuration(const DurationParts& parts)
    {
        const long double totalSeconds =
            static_cast<long double>(parts.years) * SecondsPerYear
            + static_cast<long double>(parts.months) * SecondsPerMonth
            + static_cast<long double>(parts.weeks) * SecondsPerWeek
            + static_cast<long double>(parts.days) * SecondsPerDay
            + static_cast<long double>(parts.hours) * SecondsPerHour
            + static_cast<long double>(parts.minutes) * SecondsPerMinute
            + parts.seconds;
        return static_cast<double>(std::clamp(
            totalSeconds, 0.0L, static_cast<long double>(MaxDurationSeconds)));
    }

    void DrawDurationInput(
        const char* section,
        double& totalSeconds,
        double minimumSeconds,
        bool unitsOnSameLine)
    {
        totalSeconds = std::max(totalSeconds, minimumSeconds);
        DurationParts parts = SplitDuration(totalSeconds);
        ImGui::PushID(section);

        auto DrawField = [&](const char* label, double& value, double unitSeconds,
                             double maxValue, const char* unitName)
        {
            ImGui::PushID(label);
            ImGui::TextUnformatted(label);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130.0f);
            ImGui::DragDouble("##value", &value, 1.0f, 0.0, maxValue, "%.2f");
            ImGui::SameLine();
            const double step = ImGui::GetIO().KeyCtrl ? 10.0 : 1.0;
            if (ImGui::Button("-"))
            {
                totalSeconds = std::max(0.0, totalSeconds - step * unitSeconds);
                parts = SplitDuration(totalSeconds);
            }
            ImGui::SameLine();
            const std::string help =
                std::string("Pas lent : +/- 1 ") + unitName
                + " (" + FormatNumberToTextString(unitSeconds, 0) + " secondes). "
                + "\nPas rapide : +/- 10 " + unitName
                + " (" + FormatNumberToTextString(unitSeconds * 10.0, 0)
                + " secondes) avec Ctrl + clic sur +/-.\n"
                + "Glisser pour modifier la valeur (Maj/Alt pour ajuster la vitesse).";
            if (ImGui::Button("+"))
            {
                totalSeconds = std::min(MaxDurationSeconds, totalSeconds + step * unitSeconds);
                parts = SplitDuration(totalSeconds);
            }
            ImGui::SameLine();
            HelpMarker(help.c_str());

            ImGui::PopID();
        };

        auto DrawUnit = [&](const char* label, double& value, double unitSeconds,
                            double maxValue, const char* unitName, bool first)
        {
            if (!first && unitsOnSameLine)
                ImGui::SameLine();
            DrawField(label, value, unitSeconds, maxValue, unitName);
        };
        DrawUnit("Années", parts.years, SecondsPerYear,
                 MaxDurationSeconds / SecondsPerYear, "année(s)", true);
        DrawUnit("Mois", parts.months, SecondsPerMonth, 12.0, "mois", false);
        DrawUnit("Semaines", parts.weeks, SecondsPerWeek, 4.0, "semaine(s)", false);
        DrawUnit("Jours", parts.days, SecondsPerDay, 7.0, "jour(s)", false);
        DrawUnit("Heures", parts.hours, SecondsPerHour, 24.0, "heure(s)", false);
        DrawUnit("Minutes", parts.minutes, SecondsPerMinute, 60.0, "minute(s)", false);
        DrawUnit("Secondes", parts.seconds, 1.0, 60.0, "seconde(s)", false);

        totalSeconds = std::max(minimumSeconds, JoinDuration(parts));
        ImGui::PopID();

        const std::string formatted = FormatDuration(TimeUnit::Seconde, totalSeconds);
        ImGui::Text("Temps converti : %.2f secondes (%s)",
                    totalSeconds, formatted.c_str());
        ImGui::DragDouble("Modifier directement (secondes)", &totalSeconds,
                          1.0f, minimumSeconds, MaxDurationSeconds, "%.2f s");
    }

    std::string FormatDateTimeAfter(double durationSeconds)
    {
        using Clock = std::chrono::system_clock;
        const auto now = Clock::now();
        const long double maxSeconds =
            std::chrono::duration<long double>(Clock::time_point::max() - now).count();
        if (!std::isfinite(durationSeconds) || durationSeconds > maxSeconds)
            return "Date de fin hors limites";

        const auto endTime = now + std::chrono::duration_cast<Clock::duration>(
            std::chrono::duration<double>(durationSeconds));
        const std::time_t endTimeT = Clock::to_time_t(endTime);
        std::tm localTime{};
        if (localtime_s(&localTime, &endTimeT) != 0)
            return "Date de fin indisponible";

        static constexpr const char* FrenchMonths[] = {
            "janvier", "février", "mars", "avril", "mai", "juin",
            "juillet", "août", "septembre", "octobre", "novembre", "décembre"
        };
        std::ostringstream result;
        result << localTime.tm_mday << " "
               << FrenchMonths[localTime.tm_mon] << " " << localTime.tm_year + 1900
               << " à " << std::setfill('0') << std::setw(2) << localTime.tm_hour
               << "h" << std::setw(2) << localTime.tm_min
               << " et " << std::setw(2) << localTime.tm_sec << " secondes";
        return result.str();
    }

    std::string GetSimulationEndTime(double durationSeconds)
    {
        return "La simulation se terminera le " + FormatDateTimeAfter(durationSeconds);
    }
}

void DrawRGBAnimatedBorder(const char* title)
{
    // Calculer la teinte basée sur le temps (cycle complet en ~3 secondes)
    float hue = fmodf(ImGui::GetTime() * 0.33f, 1.0f);
    ImU32 color = ImGui::GetColorU32(static_cast<ImGuiCol>(ImColor::HSV(hue, 1.0f, 1.0f)));

    ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize);

    // Récupérer la position et la taille de la fenêtre
    ImVec2 pos = ImGui::GetWindowPos();
    ImVec2 size = ImGui::GetWindowSize();

    // Dessiner la bordure animée
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    float thickness = 2.0f;
    draw_list->AddRect( pos, {pos.x + size.x, pos.y + size.y}, color, 0.0f, 0, thickness );

    ImGui::Text("Bordure RGB animée !");
    ImGui::End();
}
int main()
{
    //CreateWindow::Start();
    // [] est pour la capture des variables externes
    // () est pour l'entrée des paramètres
    // "-> void" est pour le type de retour
    // ex : "auto incremente = [&](int compteur) -> int"

    // "auto func = []() -> void" est équivalent à "auto func = []"
    std::cout << FormatDuration(TimeUnit::Year, 2.5) << '\n';
    std::cout << FormatDuration(TimeUnit::Month, 15) << '\n';
    std::cout << FormatDuration(TimeUnit::Hour, 1250) << '\n';
    std::cout << FormatDuration(TimeUnit::Seconde, 125.75) << '\n';

    using namespace std::chrono;
    std::cout << FormatDuration( TimeUnit::Month, 1.0, year_month_day{year{2026}, January, day{31}})  << '\n';
    std::cout << FormatDuration( TimeUnit::Month, 1.0, year_month_day{year{2026}, February, day{1}} ) << '\n';
    std::cout << FormatDuration( TimeUnit::Year, 1.0, year_month_day{year{2024}, February, day{29}} ) << '\n';

    auto func = []
    {
        /*if (ImGui::Begin("Choose param"))
        {
            ImGui::Text("Bonjour depuis Dear ImGui !");
            static int compteur = 0;

            // transforme mon text avec des valeur en "const char" dans la variable "ButtonText"
            char ButtonText[32];
            sprintf(ButtonText, "Cliquer ici : %d", compteur);
            // ---
            if (ImGui::Button(ButtonText))
            {
                compteur++;
            }
            ImGui::Text("Compteur : %d", compteur);

            static char str1[128] = "";
            ImGui::InputTextWithHint("input text (w/ hint)", "enter text here", str1, IM_COUNTOF(str1));
            ImGui::SameLine();
            HelpMarker("Je suis un tooltip, et ceci <-- est un InputTextWithHint");
            ImGui::Text("Je suis un text avant AlignTextToFramePadding mais après un SameLine");
            ImGui::AlignTextToFramePadding();
            ImGui::Text("Je suis un text après AlignTextToFramePadding");

            static float progress_accum = 0.0f, progress_dir = 1.0f;
            progress_accum += progress_dir * 0.4f * ImGui::GetIO().DeltaTime;
            if (progress_accum >= +1.1f) { progress_accum = +1.1f; progress_dir *= -1.0f; }
            if (progress_accum <= -0.1f) { progress_accum = -0.1f; progress_dir *= -1.0f; }
            const float progress = ImClamp(progress_accum, 0.0f, 1.0f);

            ImGui::ProgressBar(progress, ImVec2(0.0f, 0.0f));
            ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::Text("Progress Bar 0");

            char val[32];
            sprintf(val, "%f/%d", progress*200, 200);
            ImGui::ProgressBar(progress, ImVec2(0.0f, 0.0f), val);
            ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::Text("Progress Bar 0.2");

            ImGui::ProgressBar(static_cast<float>(compteur)/200.f, ImVec2(0.0f, 0.0f));
            ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::Text("Progress Bar 1");

            char buf[32];
            sprintf(buf, "%d/%d", compteur, 200);
            ImGui::ProgressBar(static_cast<float>(compteur)/200.f, ImVec2(0.0f, 0.0f), buf);
            ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::Text("Progress Bar 2");

            // Pass an animated negative value, e.g. -1.0f * (float)ImGui::GetTime() is the recommended value.
            // Adjust the factor if you want to adjust the animation speed.
            ImGui::ProgressBar(-1.0f * (float)ImGui::GetTime(), ImVec2(0.0f, 0.0f), "Searching..");
            ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
            ImGui::Text("Progress Bar 3");

            static double value1 = 50.0;
            static double value2 = 50.0;
            static double value3 = 50.0;
            static double value4 = 50.0;

            // DragDouble simple
            ImGui::DragDouble( "Valeur simple", &value1 );
            // DragDouble avec clamp [0, 100]
            ImGui::DragDouble( "Valeur clamp", &value2, 1.0f, 0.0, 100.0 );
            // DragDouble avec boutons +/- de 5
            ImGui::DragDouble("Valeur step", &value3, 1.0f, 0.0, 0.0, "%.2f", 0, 5.0 );
            // DragDouble avec clamp et step rapide
            ImGui::DragDouble("Valeur complete", &value4, 0.5f, 0.0, 100.0, "%.3f", 0, 1.0, 10.0 );

            ImGui::End();
        }
        */
       //DrawRGBAnimatedBorder("testColor");
        ImGui::Begin("Fenêtre de simulation d'investissement");
        static bool unitsOnSameLine = false;
        ImGui::Checkbox("Afficher les temporalités sur une seule ligne", &unitsOnSameLine);

        /*float hue = fmodf(ImGui::GetTime() * 0.33f, 1.0f);
        ImU32 colorRGB = ImGui::GetColorU32(static_cast<ImGuiCol>(ImColor::HSV(hue, 1.0f, 1.0f)));
        auto listOfDraw = ImGui::GetWindowDrawList();

        //---- try RGB Border
        // Calculer la teinte basée sur le temps (cycle complet en ~3 secondes)
        float hue = fmodf(ImGui::GetTime() * 0.33f, 1.0f);
        ImU32 color = ImGui::GetColorU32(static_cast<ImGuiCol>(ImColor::HSV(hue, 1.0f, 1.0f)));
        // Récupérer la position et la taille de la fenêtre
        ImVec2 pos = ImGui::GetWindowPos();
        ImVec2 size = ImGui::GetWindowSize();
        // Dessiner la bordure animée
        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        float thickness = 2.0f;
        draw_list->AddRect( pos, {pos.x + size.x, pos.y + size.y}, color, 0.0f, 0, thickness );
*/
        //ImGui::DebugFlashStyleColor((ImGuiCol)5);
        static double montant = 0, taux = 0, simulationDurationSeconds = SecondsPerMonth;
        static int isFlatTaxe = 0, nbrOfMore = 1, nbrOfEarn = 1;
        bool IsFlatTaxe = isFlatTaxe == 1;
        static std::vector<std::pair<double, double>> AdditionIntervalsSeconds{{SecondsPerMonth, 0}};
        static std::vector<double> EarnIntervalsSeconds{SecondsPerMonth};

        if (ImGui::CollapsingHeader("Paramètres de l'investissement", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::Text("indiquer le montant de départ");
            ImGui::SameLine(); HelpMarker(
                "Click and drag to edit value.\n"
                "Hold Shift/Alt for faster/slower edit.\n"
                "Double-Click or Ctrl+Click to input value.\n"
                "Click or Ctrl+Click on button '+' to incremente/faster_incremente value.\n"
                "Click or Ctrl+Click on button '-' to decremente/faster_decremente value.");
            ImGui::DragDouble("##montantDD", &montant, 100., 0., DBL_MAX, "%.2f€", 0., 100., 1000.);

            ImGui::Text("indiquer le taux annuel");
            ImGui::SameLine(); HelpMarker(
                "Pas lent : +/- 0,01 point de pourcentage.\n"
                "Pas rapide : +/- 0,1 point de pourcentage avec Ctrl + clic sur +/-.\n"
                "Glisser pour modifier le taux; Maj/Alt ajustent la vitesse.\n"
                "Double-clic ou Ctrl+clic sur la valeur pour la saisir.");
            ImGui::DragDouble("##tauxDD", &taux, 0.01, 0., 100., "%.2f%%", 0., 0.01, 0.1);

            if (ImGui::CollapsingHeader("Gain d'argent"))
            {
                ImGui::BeginChild("##masterChildGain", {0,0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AutoResizeX);
                ImGui::DragDouble("Nombre d'éléments dans la liste qui suit##gain", &nbrOfEarn, 0, 1, 100, nullptr,0, 1, 5);
                if (EarnIntervalsSeconds.size() < nbrOfEarn) EarnIntervalsSeconds.resize(nbrOfEarn, SecondsPerMonth);
                if (EarnIntervalsSeconds.size() > nbrOfEarn) EarnIntervalsSeconds.resize(nbrOfEarn);
                for (int i = 0; i < nbrOfEarn; ++i)
                {
                    ImGui::PushID(i);
                    ImGui::BeginChild("##childGain",{0,0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AutoResizeX);

                    ImGui::Text("Délai entre deux versements de revenus");
                    DrawDurationInput("##eachMonthDD", EarnIntervalsSeconds[i], 1.0, unitsOnSameLine);
                    const std::string nextIncomeDate = FormatDateTimeAfter(EarnIntervalsSeconds[i]);
                    ImGui::Text("Prochain versement de revenus le %s", nextIncomeDate.c_str());

                    ImGui::EndChild();
                    ImGui::PopID();
                }
                ImGui::EndChild();
            }
            //ImGui::Spacing();
            if (ImGui::CollapsingHeader("Ajout d'argent"))
            {
                ImGui::BeginChild("##masterChildAjout", {0,0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AutoResizeX);
                ImGui::DragDouble("Nombre d'éléments dans la liste qui suit##ajout", &nbrOfMore, 0, 1, 100, nullptr,0, 1, 5);
                if (AdditionIntervalsSeconds.size() < nbrOfMore) AdditionIntervalsSeconds.resize(nbrOfMore, {SecondsPerMonth, 0.0});
                if (AdditionIntervalsSeconds.size() > nbrOfMore) AdditionIntervalsSeconds.resize(nbrOfMore);
                for (int i = 0; i < nbrOfMore; ++i)
                {
                    ImGui::PushID(i);
                    ImGui::BeginChild("##childAjout",{0,0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AutoResizeX);

                    ImGui::Text("Ajouter %.2f€", AdditionIntervalsSeconds[i].second);
                    DrawDurationInput("##monthMoreDD", AdditionIntervalsSeconds[i].first, 1.0, unitsOnSameLine);
                    const std::string nextAdditionDate =
                        FormatDateTimeAfter(AdditionIntervalsSeconds[i].first);
                    ImGui::Text("Votre prochain ajout de %.2f€ sera effectué le %s",
                                AdditionIntervalsSeconds[i].second, nextAdditionDate.c_str());
                    ImGui::DragDouble("##moreDD", &AdditionIntervalsSeconds[i].second, 1., 0., DBL_MAX, "%.2f€", 0., 100., 1000.);

                    ImGui::EndChild();
                    ImGui::PopID();
                }
                ImGui::EndChild();
            }

            ImGui::Text("Switch FlatTaxe");
            ImGui::SameLine(); HelpMarker("Si 'True' : 30% de revenu en moins");
            //ImGui::SameLine();
            const char* FlatTaxeValue = isFlatTaxe == 1 ? "True" : "False";
            ImGui::SliderInt("##flatTaxe", &isFlatTaxe, 0, 1, FlatTaxeValue, ImGuiSliderFlags_NoInput);

            ImGui::Text("Durée de la simulation");
            DrawDurationInput("##monthOfSimuDD", simulationDurationSeconds, 0.0, unitsOnSameLine);
            const std::string endTime = GetSimulationEndTime(simulationDurationSeconds);
            ImGui::Text("%s", endTime.c_str());
        }

        static std::string resultString;
        if (ImGui::Button("Faire la simulation !"))
        {
            try
            {
                Invest inv {montant, taux, IsFlatTaxe, AdditionIntervalsSeconds,
                            EarnIntervalsSeconds, simulationDurationSeconds};
                resultString = inv.Info();
            }
            catch (const std::invalid_argument& error)
            {
                resultString = "Simulation impossible : " + std::string(error.what());
            }
            catch (const std::length_error& error)
            {
                resultString = "Simulation impossible : " + std::string(error.what());
            }
            catch (const std::overflow_error& error)
            {
                resultString = "Simulation impossible : " + std::string(error.what());
            }
        }
        ImVec4 colortext {0.5,0.5,1,1};
        ImGui::TextColored(colortext, resultString.c_str());

        ImGui::End();
    };
    CreateWindow::Start(func);
    return 0;
}
