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
#include "WindowUtils/InvestDashboard.h"
#include "WindowUtils/DurationInput.h"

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
    constexpr double SecondsPerMonth = DurationInput::SecondsPerMonth;
    constexpr double SecondsPerYear = DurationInput::SecondsPerYear;
    using SimulationClock = std::chrono::system_clock;

    std::string FormatDateTimeAfter(
        double durationSeconds,
        SimulationClock::time_point simulationStart)
    {
        const long double maxSeconds =
            std::chrono::duration<long double>(
                SimulationClock::time_point::max() - simulationStart).count();
        if (!std::isfinite(durationSeconds) || durationSeconds < 0.0
            || durationSeconds > maxSeconds)
            return "Date de fin hors limites";

        const auto endTime = simulationStart + std::chrono::duration_cast<SimulationClock::duration>(
            std::chrono::duration<double>(durationSeconds));
        const std::time_t endTimeT = SimulationClock::to_time_t(endTime);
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

    std::string FormatDateTimeAfter(double durationSeconds)
    {
        return FormatDateTimeAfter(durationSeconds, SimulationClock::now());
    }

    double GetEffectiveStart(double startDelaySeconds, bool startAtSimulationStart)
    {
        return startAtSimulationStart ? 0.0 : startDelaySeconds;
    }

    double GetEffectiveEnd(
        double startSeconds,
        double endDelaySeconds,
        bool endAtSimulationEnd,
        double simulationDurationSeconds)
    {
        if (endAtSimulationEnd || startSeconds >= simulationDurationSeconds)
            return simulationDurationSeconds;
        return startSeconds + std::min(endDelaySeconds, simulationDurationSeconds - startSeconds);
    }

    double AddDurationsForDisplay(double firstSeconds, double secondSeconds)
    {
        const double maximumSeconds = DurationInput::MaximumSeconds;
        return secondSeconds > maximumSeconds - firstSeconds
            ? maximumSeconds
            : firstSeconds + secondSeconds;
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
    /*std::cout << FormatDuration(TimeUnit::Year, 2.5) << '\n';
    std::cout << FormatDuration(TimeUnit::Month, 15) << '\n';
    std::cout << FormatDuration(TimeUnit::Hour, 1250) << '\n';
    std::cout << FormatDuration(TimeUnit::Seconde, 125.75) << '\n';

    using namespace std::chrono;
    std::cout << FormatDuration( TimeUnit::Month, 1.0, year_month_day{year{2026}, January, day{31}})  << '\n';
    std::cout << FormatDuration( TimeUnit::Month, 1.0, year_month_day{year{2026}, February, day{1}} ) << '\n';
    std::cout << FormatDuration( TimeUnit::Year, 1.0, year_month_day{year{2024}, February, day{29}} ) << '\n';
*/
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
        static bool simulationDurationOnSameLine = false;
        static std::vector<bool> incomeDurationLayouts;
        static std::vector<bool> incomeStartDurationLayouts;
        static std::vector<bool> incomeEndDurationLayouts;
        static std::vector<bool> additionDurationLayouts;
        static std::vector<bool> additionStartDurationLayouts;
        static std::vector<bool> additionEndDurationLayouts;
        static bool showDashboard = false;
        static InvestDashboard dashboard;
        if (ImGui::Checkbox("Afficher les temporalités sur une seule ligne", &unitsOnSameLine))
        {
            std::fill(incomeDurationLayouts.begin(), incomeDurationLayouts.end(), unitsOnSameLine);
            std::fill(incomeStartDurationLayouts.begin(), incomeStartDurationLayouts.end(), unitsOnSameLine);
            std::fill(incomeEndDurationLayouts.begin(), incomeEndDurationLayouts.end(), unitsOnSameLine);
            std::fill(additionDurationLayouts.begin(), additionDurationLayouts.end(), unitsOnSameLine);
            std::fill(additionStartDurationLayouts.begin(), additionStartDurationLayouts.end(), unitsOnSameLine);
            std::fill(additionEndDurationLayouts.begin(), additionEndDurationLayouts.end(), unitsOnSameLine);
            simulationDurationOnSameLine = unitsOnSameLine;
        }

        auto DrawScheduleDuration = [&](const char* layoutLabel, const char* durationId,
                                        double& seconds, std::vector<bool>& layouts,
                                        std::size_t index, bool disabled,
                                        double minimumSeconds)
        {
            bool sameLine = layouts[index];
            if (ImGui::Checkbox(layoutLabel, &sameLine))
                layouts[index] = sameLine;
            ImGui::BeginDisabled(disabled);
            DurationInput::Draw(
                durationId, seconds, minimumSeconds, sameLine,
                DurationInput::MaximumSeconds);
            ImGui::EndDisabled();
        };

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
        static std::vector<InvestAdditionSchedule> AdditionSchedules{
            {SecondsPerMonth, 0.0, 0.0, 0.0, true, true}};
        static std::vector<InvestIncomeSchedule> IncomeSchedules{
            {SecondsPerMonth, 0.0, 0.0, true, true}};
        const auto simulationStart = SimulationClock::now();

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
                if (IncomeSchedules.size() < static_cast<std::size_t>(nbrOfEarn))
                    IncomeSchedules.resize(
                        static_cast<std::size_t>(nbrOfEarn),
                        {SecondsPerMonth, 0.0, 0.0, true, true});
                if (IncomeSchedules.size() > static_cast<std::size_t>(nbrOfEarn))
                    IncomeSchedules.resize(static_cast<std::size_t>(nbrOfEarn));
                incomeDurationLayouts.resize(IncomeSchedules.size(), unitsOnSameLine);
                incomeStartDurationLayouts.resize(IncomeSchedules.size(), unitsOnSameLine);
                incomeEndDurationLayouts.resize(IncomeSchedules.size(), unitsOnSameLine);
                for (int i = 0; i < nbrOfEarn; ++i)
                {
                    ImGui::PushID(i);
                    ImGui::BeginChild("##childGain",{0,0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AutoResizeX);
                    InvestIncomeSchedule& schedule = IncomeSchedules[static_cast<std::size_t>(i)];

                    ImGui::Text("Fréquence de versement des revenus");
                    DrawScheduleDuration(
                        "Afficher les temporalités sur une seule ligne##income-frequency-layout",
                        "##eachMonthDD", schedule.intervalSeconds, incomeDurationLayouts,
                        static_cast<std::size_t>(i), false, 1.0);

                    ImGui::Checkbox(
                        "Le début correspond au début de la simulation##income-start",
                        &schedule.startAtSimulationStart);
                    ImGui::Text("Délai entre le début de la simulation et le début des gains");
                    DrawScheduleDuration(
                        "Afficher les temporalités sur une seule ligne##income-start-layout",
                        "##income-start-delay", schedule.startDelaySeconds,
                        incomeStartDurationLayouts, static_cast<std::size_t>(i),
                        schedule.startAtSimulationStart, 0.0);

                    ImGui::Checkbox(
                        "La fin correspond à la fin de la simulation##income-end",
                        &schedule.endAtSimulationEnd);
                    ImGui::Text("Durée entre le début des gains et leur arrêt");
                    DrawScheduleDuration(
                        "Afficher les temporalités sur une seule ligne##income-end-layout",
                        "##income-end-delay", schedule.endDelaySeconds,
                        incomeEndDurationLayouts, static_cast<std::size_t>(i),
                        schedule.endAtSimulationEnd, 0.0);

                    const double startSeconds = GetEffectiveStart(
                        schedule.startDelaySeconds, schedule.startAtSimulationStart);
                    const double endSeconds = GetEffectiveEnd(
                        startSeconds, schedule.endDelaySeconds,
                        schedule.endAtSimulationEnd, simulationDurationSeconds);
                    const double firstPaymentSeconds =
                        AddDurationsForDisplay(startSeconds, schedule.intervalSeconds);
                    const double secondPaymentSeconds =
                        AddDurationsForDisplay(firstPaymentSeconds, schedule.intervalSeconds);
                    const std::string startDate =
                        FormatDateTimeAfter(startSeconds, simulationStart);
                    const std::string firstIncomeDate =
                        FormatDateTimeAfter(firstPaymentSeconds, simulationStart);
                    const std::string secondIncomeDate =
                        FormatDateTimeAfter(secondPaymentSeconds, simulationStart);
                    const std::string endDate = FormatDateTimeAfter(endSeconds, simulationStart);
                    ImGui::Text("Les gains commencent le %s", startDate.c_str());
                    ImGui::Text("Premier versement prévu le %s", firstIncomeDate.c_str());
                    ImGui::Text("Deuxième versement prévu le %s", secondIncomeDate.c_str());
                    ImGui::Text("Les gains s'arrêtent le %s", endDate.c_str());
                    if (firstPaymentSeconds > endSeconds
                        || firstPaymentSeconds > simulationDurationSeconds)
                        ImGui::TextWrapped("Aucun versement de cet échéancier n'aura lieu pendant la simulation.");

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
                if (AdditionSchedules.size() < static_cast<std::size_t>(nbrOfMore))
                    AdditionSchedules.resize(
                        static_cast<std::size_t>(nbrOfMore),
                        {SecondsPerMonth, 0.0, 0.0, 0.0, true, true});
                if (AdditionSchedules.size() > static_cast<std::size_t>(nbrOfMore))
                    AdditionSchedules.resize(static_cast<std::size_t>(nbrOfMore));
                additionDurationLayouts.resize(AdditionSchedules.size(), unitsOnSameLine);
                additionStartDurationLayouts.resize(AdditionSchedules.size(), unitsOnSameLine);
                additionEndDurationLayouts.resize(AdditionSchedules.size(), unitsOnSameLine);
                for (int i = 0; i < nbrOfMore; ++i)
                {
                    ImGui::PushID(i);
                    ImGui::BeginChild("##childAjout",{0,0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AutoResizeX);
                    InvestAdditionSchedule& schedule = AdditionSchedules[static_cast<std::size_t>(i)];

                    ImGui::Text("Montant de chaque ajout");
                    ImGui::DragDouble(
                        "##moreDD", &schedule.amount, 1.0, 0.0, DBL_MAX,
                        "%.2f€", 0, 100.0, 1000.0);
                    ImGui::Text("Fréquence des ajouts");
                    DrawScheduleDuration(
                        "Afficher les temporalités sur une seule ligne##addition-frequency-layout",
                        "##monthMoreDD", schedule.intervalSeconds,
                        additionDurationLayouts, static_cast<std::size_t>(i), false, 1.0);

                    ImGui::Checkbox(
                        "Le début correspond au début de la simulation##addition-start",
                        &schedule.startAtSimulationStart);
                    ImGui::Text("Délai entre le début de la simulation et le début des ajouts");
                    DrawScheduleDuration(
                        "Afficher les temporalités sur une seule ligne##addition-start-layout",
                        "##addition-start-delay", schedule.startDelaySeconds,
                        additionStartDurationLayouts, static_cast<std::size_t>(i),
                        schedule.startAtSimulationStart, 0.0);

                    ImGui::Checkbox(
                        "La fin correspond à la fin de la simulation##addition-end",
                        &schedule.endAtSimulationEnd);
                    ImGui::Text("Durée entre le début des ajouts et leur arrêt");
                    DrawScheduleDuration(
                        "Afficher les temporalités sur une seule ligne##addition-end-layout",
                        "##addition-end-delay", schedule.endDelaySeconds,
                        additionEndDurationLayouts, static_cast<std::size_t>(i),
                        schedule.endAtSimulationEnd, 0.0);

                    const double startSeconds = GetEffectiveStart(
                        schedule.startDelaySeconds, schedule.startAtSimulationStart);
                    const double endSeconds = GetEffectiveEnd(
                        startSeconds, schedule.endDelaySeconds,
                        schedule.endAtSimulationEnd, simulationDurationSeconds);
                    const double firstAdditionSeconds =
                        AddDurationsForDisplay(startSeconds, schedule.intervalSeconds);
                    const double secondAdditionSeconds =
                        AddDurationsForDisplay(firstAdditionSeconds, schedule.intervalSeconds);
                    const std::string startDate =
                        FormatDateTimeAfter(startSeconds, simulationStart);
                    const std::string firstAdditionDate =
                        FormatDateTimeAfter(firstAdditionSeconds, simulationStart);
                    const std::string secondAdditionDate =
                        FormatDateTimeAfter(secondAdditionSeconds, simulationStart);
                    const std::string endDate = FormatDateTimeAfter(endSeconds, simulationStart);
                    ImGui::Text("Les ajouts commencent le %s", startDate.c_str());
                    ImGui::Text("Premier ajout de %.2f€ prévu le %s",
                                schedule.amount, firstAdditionDate.c_str());
                    ImGui::Text("Deuxième ajout de %.2f€ prévu le %s",
                                schedule.amount, secondAdditionDate.c_str());
                    ImGui::Text("Les ajouts s'arrêtent le %s", endDate.c_str());
                    if (firstAdditionSeconds > endSeconds
                        || firstAdditionSeconds > simulationDurationSeconds)
                        ImGui::TextWrapped("Aucun ajout de cet échéancier n'aura lieu pendant la simulation.");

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
            ImGui::Checkbox(
                "Afficher les temporalités sur une seule ligne##simulation-duration",
                &simulationDurationOnSameLine);
            DurationInput::Draw(
                "##monthOfSimuDD", simulationDurationSeconds, 0.0,
                simulationDurationOnSameLine);
            const std::string endTime = GetSimulationEndTime(simulationDurationSeconds);
            ImGui::Text("%s", endTime.c_str());
        }

        static std::string resultString;
        static char simulationName[128]{};
        ImGui::InputText("Nom de la simulation (facultatif)", simulationName, sizeof(simulationName));
        if (ImGui::Button("Générer 6 simulations par défaut"))
        {
            try
            {
                Invest prudent{
                    2500.0,
                    3.5,
                    true,
                    {{DurationInput::SecondsPerMonth, 150.0, 0.0, 0.0, true, true}},
                    {{DurationInput::SecondsPerMonth, 0.0, 0.0, true, true}},
                    10.0 * DurationInput::SecondsPerYear
                };
                Invest dynamique{
                    8000.0,
                    8.5,
                    false,
                    {
                        {DurationInput::SecondsPerMonth, 250.0, 0.0, 0.0, true, true},
                        {DurationInput::SecondsPerYear, 1000.0, 0.0, 0.0, true, true}
                    },
                    {{3.0 * DurationInput::SecondsPerMonth, 0.0, 0.0, true, true}},
                    15.0 * DurationInput::SecondsPerYear
                };
                Invest sansAjouts{
                    25000.0,
                    1.2,
                    true,
                    {},
                    {{DurationInput::SecondsPerMonth, 0.0, 0.0, true, true}},
                    20.0 * DurationInput::SecondsPerYear
                };
                Invest calendriersMultiples{
                    5000.0,
                    4.75,
                    true,
                    {
                        {DurationInput::SecondsPerMonth, 50.0, 0.0, 0.0, true, true},
                        {3.0 * DurationInput::SecondsPerMonth, 250.0,
                         2.0 * DurationInput::SecondsPerYear,
                         4.0 * DurationInput::SecondsPerYear, false, false},
                        {DurationInput::SecondsPerYear, 900.0, 0.0, 0.0, true, true},
                        {2.0 * DurationInput::SecondsPerMonth, 20.0,
                         1.5 * DurationInput::SecondsPerYear,
                         5.0 * DurationInput::SecondsPerYear, false, false},
                        {DurationInput::SecondsPerWeek, 5.0, 0.0,
                         2.0 * DurationInput::SecondsPerYear, true, false},
                        {6.0 * DurationInput::SecondsPerMonth, 1000.0,
                         8.0 * DurationInput::SecondsPerYear, 0.0, false, true}
                    },
                    {
                        {DurationInput::SecondsPerMonth, 0.0, 0.0, true, true},
                        {3.0 * DurationInput::SecondsPerMonth,
                         4.0 * DurationInput::SecondsPerYear,
                         3.0 * DurationInput::SecondsPerYear, false, false}
                    },
                    15.0 * DurationInput::SecondsPerYear
                };
                Invest microVersements{
                    0.01,
                    0.01,
                    false,
                    {
                        {DurationInput::SecondsPerWeek, 0.01, 0.0, 0.0, true, true},
                        {DurationInput::SecondsPerWeek, 0.005,
                         DurationInput::SecondsPerYear,
                         12.0 * DurationInput::SecondsPerYear, false, false},
                        {DurationInput::SecondsPerMonth, 0.10,
                         5.0 * DurationInput::SecondsPerYear,
                         10.0 * DurationInput::SecondsPerYear, false, false}
                    },
                    {{DurationInput::SecondsPerMonth, 0.0, 0.0, true, true}},
                    25.0 * DurationInput::SecondsPerYear
                };
                Invest grandeEchelle{
                    1000000000.0,
                    2.5,
                    true,
                    {
                        {DurationInput::SecondsPerYear, 250000.0,
                         19.0 * DurationInput::SecondsPerYear,
                         1.0 * DurationInput::SecondsPerYear, false, false},
                        {3.0 * DurationInput::SecondsPerMonth, 15000.0,
                         3.0 * DurationInput::SecondsPerYear,
                         0.5 * DurationInput::SecondsPerYear, false, false},
                        {12.0 * DurationInput::SecondsPerYear, 300000000.0,
                         0.0, 0.0, true, true}
                    },
                    {
                        {DurationInput::SecondsPerYear,
                         3.0 * DurationInput::SecondsPerYear, 0.0, false, true},
                        {6.0 * DurationInput::SecondsPerMonth, 0.0, 0.0, true, true}
                    },
                    20.0 * DurationInput::SecondsPerYear
                };

                dashboard.AddSimulation(prudent.Result(), "Épargne prudente");
                dashboard.AddSimulation(dynamique.Result(), "Portefeuille dynamique");
                dashboard.AddSimulation(sansAjouts.Result(), "Capital sans ajouts");
                dashboard.AddSimulation(calendriersMultiples.Result(), "Échéanciers multiples");
                dashboard.AddSimulation(microVersements.Result(), "Micro-versements hebdomadaires");
                dashboard.AddSimulation(grandeEchelle.Result(), "Capital à grande échelle");
                showDashboard = true;
            }
            catch (const std::invalid_argument& error)
            {
                resultString = "Simulations de démonstration impossibles : " + std::string(error.what());
            }
            catch (const std::length_error& error)
            {
                resultString = "Simulations de démonstration impossibles : " + std::string(error.what());
            }
            catch (const std::overflow_error& error)
            {
                resultString = "Simulations de démonstration impossibles : " + std::string(error.what());
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Ouvrir le dashboard"))
            showDashboard = true;
        ImGui::SameLine();
        if (ImGui::Button("Faire la simulation !"))
        {
            try
            {
                Invest inv {montant, taux, IsFlatTaxe, AdditionSchedules,
                            IncomeSchedules, simulationDurationSeconds};
                resultString = inv.Info();
                dashboard.AddSimulation(inv.Result(), simulationName);
                simulationName[0] = '\0';
                showDashboard = true;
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
        ImGui::TextColored(colortext, "%s", resultString.c_str());
        if (ImGui::BeginPopupContextItem("##copy-result-popup"))
        {
            if (ImGui::MenuItem("Copier le texte du résultat"))
                ImGui::SetClipboardText(resultString.c_str());
            ImGui::EndPopup();
        }

        ImGui::End();
        dashboard.Draw(&showDashboard);
    };
    CreateWindow::Start(func);
    return 0;
}
