#include "InvestDashboard.h"

#include "DurationInput.h"
#include "FormatNumber.h"
#include "imguiCustom.h"
#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
    constexpr double SecondsPerYear = 365.0 * 24.0 * 60.0 * 60.0;

    std::string FormatMoney(double value)
    {
        return FormatNumberToTextString(value, 8);
    }

    bool GetDataPointAtTime(
        const InvestSimulationResult& simulation,
        double elapsedYears,
        InvestDataPoint& point)
    {
        if (simulation.timeline.empty()
            || elapsedYears < simulation.timeline.front().elapsedYears
            || elapsedYears > simulation.timeline.back().elapsedYears)
            return false;

        const auto* first = simulation.timeline.data();
        const auto* end = first + simulation.timeline.size();
        const auto* upper = std::upper_bound(
            first, end, elapsedYears,
            [](double time, const InvestDataPoint& candidate)
            {
                return time < candidate.elapsedYears;
            });
        if (upper == first)
        {
            point = *first;
            return true;
        }
        if (upper == end)
        {
            point = *(end - 1);
            return true;
        }

        const auto* lower = upper - 1;
        const double timeSpan = upper->elapsedYears - lower->elapsedYears;
        const double fraction = timeSpan > 0.0
            ? (elapsedYears - lower->elapsedYears) / timeSpan
            : 0.0;
        auto Interpolate = [&](double InvestDataPoint::*field)
        {
            return lower->*field + fraction * (upper->*field - lower->*field);
        };
        point.elapsedYears = elapsedYears;
        point.totalCapital = Interpolate(&InvestDataPoint::totalCapital);
        point.totalContributions = Interpolate(&InvestDataPoint::totalContributions);
        point.accumulatedInterest = Interpolate(&InvestDataPoint::accumulatedInterest);
        point.incomeAtEvent = Interpolate(&InvestDataPoint::incomeAtEvent);
        point.contributionAtEvent = Interpolate(&InvestDataPoint::contributionAtEvent);
        point.totalContributionsWithoutAdditionalContributions =
            Interpolate(&InvestDataPoint::totalContributionsWithoutAdditionalContributions);
        point.totalCapitalWithoutAdditionalContributions =
            Interpolate(&InvestDataPoint::totalCapitalWithoutAdditionalContributions);
        point.accumulatedInterestWithoutAdditionalContributions =
            Interpolate(&InvestDataPoint::accumulatedInterestWithoutAdditionalContributions);
        point.incomeWithoutAdditionalContributionsAtEvent =
            Interpolate(&InvestDataPoint::incomeWithoutAdditionalContributionsAtEvent);
        return true;
    }

    void AppendSimulationParameters(std::ostringstream& output, const InvestSimulationResult& simulation)
    {
        output << "Simulation : " << simulation.name << '\n'
               << "Capital initial : " << FormatMoney(simulation.initialCapital) << " EUR\n"
               << "Taux annuel : " << FormatNumberToTextString(simulation.annualRatePercent, 8) << " %\n"
               << "Flat tax : " << (simulation.flatTax ? "oui" : "non") << '\n'
               << "Duree (secondes) : " << FormatNumberToTextString(simulation.durationSeconds, 8) << '\n'
               << "Frequences de revenus (secondes) :";
        for (double interval : simulation.incomeIntervalsSeconds)
            output << ' ' << FormatNumberToTextString(interval, 8);
        output << '\n' << "Ajouts (intervalle en secondes, montant en EUR) :";
        for (const auto& addition : simulation.additionIntervalsSeconds)
            output << " (" << FormatNumberToTextString(addition.first, 8)
                   << ", " << FormatMoney(addition.second) << ')';
        output << '\n';
    }

    void AppendDataAtTime(
        std::ostringstream& output,
        const InvestSimulationResult& simulation,
        double elapsedSeconds)
    {
        const double elapsedYears = elapsedSeconds / SecondsPerYear;
        output << "Temps cible : " << FormatNumberToTextString(elapsedSeconds, 8)
               << " secondes (" << FormatNumberToTextString(elapsedYears, 12) << " annees)\n";
        InvestDataPoint point;
        if (!GetDataPointAtTime(simulation, elapsedYears, point))
        {
            output << "Ce temps est hors de la duree de cette simulation.\n";
            return;
        }
        output << "Capital avec ajouts : " << FormatMoney(point.totalCapital) << " EUR\n"
               << "Apports cumules avec ajouts : " << FormatMoney(point.totalContributions) << " EUR\n"
               << "Interets cumules avec ajouts : " << FormatMoney(point.accumulatedInterest) << " EUR\n"
               << "Revenu a cet instant avec ajouts : " << FormatMoney(point.incomeAtEvent) << " EUR\n"
               << "Ajout personnel a cet instant : " << FormatMoney(point.contributionAtEvent) << " EUR\n"
               << "Capital sans ajouts : "
               << FormatMoney(point.totalCapitalWithoutAdditionalContributions) << " EUR\n"
               << "Apports sans ajouts : "
               << FormatMoney(point.totalContributionsWithoutAdditionalContributions) << " EUR\n"
               << "Interets cumules sans ajouts : "
               << FormatMoney(point.accumulatedInterestWithoutAdditionalContributions) << " EUR\n"
               << "Revenu a cet instant sans ajouts : "
               << FormatMoney(point.incomeWithoutAdditionalContributionsAtEvent) << " EUR\n";
    }

    std::string BuildCurveClipboardText(
        const std::vector<InvestSimulationResult>& simulations,
        const std::vector<std::size_t>& visibleIndices,
        double elapsedSeconds)
    {
        std::ostringstream output;
        output << "Comparaison des courbes au temps cible\n\n";
        for (std::size_t index : visibleIndices)
        {
            const InvestSimulationResult& simulation = simulations[index];
            AppendSimulationParameters(output, simulation);
            AppendDataAtTime(output, simulation, elapsedSeconds);
            output << '\n';
        }
        return output.str();
    }

    std::string BuildSimulationClipboardText(
        const InvestSimulationResult& simulation,
        const std::string& chartDetails,
        double elapsedSeconds)
    {
        std::ostringstream output;
        AppendSimulationParameters(output, simulation);
        output << chartDetails << '\n';
        AppendDataAtTime(output, simulation, elapsedSeconds);
        return output.str();
    }

    std::string BuildStatisticsClipboardText(const InvestSimulationResult& simulation)
    {
        std::ostringstream output;
        AppendSimulationParameters(output, simulation);
        output << "Capital final avec ajouts : " << FormatMoney(simulation.finalCapital) << " EUR\n"
               << "Capital final sans ajouts : "
               << FormatMoney(simulation.finalCapitalWithoutAdditionalContributions) << " EUR\n"
               << "Apports totaux avec ajouts : " << FormatMoney(simulation.totalContributions) << " EUR\n"
               << "Apports totaux sans ajouts : " << FormatMoney(simulation.initialCapital) << " EUR\n"
               << "Ajouts personnels : " << FormatMoney(simulation.totalAdditionalContributions) << " EUR\n"
               << "Interets avec ajouts : " << FormatMoney(simulation.totalInterest) << " EUR\n"
               << "Interets sans ajouts : "
               << FormatMoney(simulation.totalInterestWithoutAdditionalContributions) << " EUR\n"
               << "Rendement sur apports : "
               << FormatNumberToTextString(simulation.returnOnContributionsPercent, 8) << " %\n";
        if (simulation.hasAnnualizedReturn)
            output << "Rendement annualise sans ajouts : "
                   << FormatNumberToTextString(simulation.annualizedReturnPercent, 8) << " %\n";
        else
            output << "Rendement annualise sans ajouts : N/D\n";

        output << "Versements d'interets : " << simulation.incomePaymentCount << '\n'
               << "Revenu moyen avec ajouts : " << FormatMoney(simulation.averageIncome) << " EUR\n"
               << "Revenu minimum avec ajouts : " << FormatMoney(simulation.minimumIncome) << " EUR\n"
               << "Revenu maximum avec ajouts : " << FormatMoney(simulation.maximumIncome) << " EUR\n"
               << "Dernier revenu avec ajouts : " << FormatMoney(simulation.lastIncome) << " EUR\n"
               << "Ecart-type des revenus avec ajouts : "
               << FormatMoney(simulation.incomeStandardDeviation) << " EUR\n"
               << "Revenu moyen sans ajouts : "
               << FormatMoney(simulation.averageIncomeWithoutAdditionalContributions) << " EUR\n"
               << "Revenu minimum sans ajouts : "
               << FormatMoney(simulation.minimumIncomeWithoutAdditionalContributions) << " EUR\n"
               << "Revenu maximum sans ajouts : "
               << FormatMoney(simulation.maximumIncomeWithoutAdditionalContributions) << " EUR\n"
               << "Dernier revenu sans ajouts : "
               << FormatMoney(simulation.lastIncomeWithoutAdditionalContributions) << " EUR\n"
               << "Ecart-type des revenus sans ajouts : "
               << FormatMoney(simulation.incomeStandardDeviationWithoutAdditionalContributions) << " EUR\n"
               << "Nombre d'ajouts personnels : " << simulation.contributionPaymentCount << '\n'
               << "Ajout moyen : " << FormatMoney(simulation.averageContribution) << " EUR\n"
               << "Ajout maximum : " << FormatMoney(simulation.maximumContribution) << " EUR\n";
        AppendDataAtTime(output, simulation, simulation.durationSeconds);
        return output.str();
    }

    bool DrawMetricCheckbox(const char* label, bool* value)
    {
        const bool changed = ImGui::Checkbox(label, value);
        ImGui::SameLine();
        return changed;
    }

    bool BeginResizableSection(const char* id, float initialHeight)
    {
        const float maxSize = std::numeric_limits<float>::max();
        ImGui::SetNextWindowSizeConstraints(ImVec2(500.0f, 160.0f), ImVec2(maxSize, maxSize));
        return ImGui::BeginChild(
            id,
            ImVec2(-std::numeric_limits<float>::min(), initialHeight),
            ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX | ImGuiChildFlags_ResizeY);
    }

    struct StatisticColumn
    {
        const char* name;
        const char* description;
    };

    constexpr std::array<StatisticColumn, 20> StatisticColumns = {{
        {"Simulation", "Nom de cette simulation. Il permet de retrouver et comparer un essai dans les graphiques."},
        {"Capital initial", "Somme investie au départ. Elle sert de base au calcul des intérêts composés."},
        {"Taux annuel", "Taux annuel brut configuré. Il aide à comparer les hypothèses de rendement entre simulations."},
        {"Flat tax", "Indique si la flat tax de 30 % est appliquée aux intérêts. Utile pour comparer les rendements nets et bruts."},
        {"Durée (années)", "Horizon simulé, exprimé en années de 365 jours. Il permet de comparer des scénarios de durées différentes."},
        {"Capital final", "Valeur totale à la fin, apports et intérêts compris. C'est le montant estimé disponible au terme."},
        {"Apports totaux", "Capital initial et versements supplémentaires cumulés. Sert à distinguer l'argent investi de la croissance."},
        {"Ajouts", "Somme des versements supplémentaires, hors capital initial. Utile pour mesurer l'effort d'épargne ajouté."},
        {"Intérêts", "Total des intérêts générés pendant la simulation, après l'effet éventuel de la flat tax."},
        {"Intérêts / apports", "Intérêts générés rapportés aux apports totaux, en pourcentage. Indique le gain par rapport à l'argent investi."},
        {"Rendement annualisé", "Taux composé annualisé calculé seulement sans versements supplémentaires. N/D avec apports périodiques, car leur date fausserait cette comparaison."},
        {"Versements", "Nombre de versements d'intérêts. Permet de vérifier la fréquence et le volume des événements simulés."},
        {"Revenu moyen", "Montant moyen d'un versement d'intérêts. Donne une indication du revenu périodique moyen."},
        {"Revenu min.", "Plus petit versement d'intérêts observé. Utile pour connaître le revenu périodique minimal."},
        {"Revenu max.", "Plus grand versement d'intérêts observé. Utile pour repérer le revenu périodique maximal."},
        {"Écart-type", "Dispersion des montants des versements autour de leur moyenne. Une valeur élevée indique des revenus périodiques moins réguliers."},
        {"Dernier revenu", "Montant du dernier versement d'intérêts de la période. Indique le revenu observé en fin de simulation."},
        {"Ajouts (nombre)", "Nombre de versements supplémentaires. Permet de vérifier le calendrier des apports."},
        {"Ajout moyen", "Montant moyen d'un versement supplémentaire. Utile pour résumer l'effort d'épargne périodique."},
        {"Ajout max.", "Plus grand versement supplémentaire effectué. Utile pour repérer les apports ponctuels les plus importants."}
    }};

    bool HaveSameInputs(const InvestSimulationResult& left, const InvestSimulationResult& right)
    {
        return left.initialCapital == right.initialCapital
            && left.annualRatePercent == right.annualRatePercent
            && left.durationSeconds == right.durationSeconds
            && left.flatTax == right.flatTax
            && left.incomeIntervalsSeconds == right.incomeIntervalsSeconds
            && left.additionIntervalsSeconds == right.additionIntervalsSeconds;
    }

    std::vector<std::size_t> GetVisibleSimulationIndices(
        const std::vector<InvestSimulationResult>& simulations,
        bool hideDuplicates,
        const std::vector<bool>* hiddenSimulations = nullptr)
    {
        std::vector<std::size_t> indices;
        indices.reserve(simulations.size());
        for (std::size_t i = 0; i < simulations.size(); ++i)
        {
            if (hiddenSimulations != nullptr
                && i < hiddenSimulations->size()
                && (*hiddenSimulations)[i])
                continue;

            const bool duplicate = hideDuplicates
                && std::any_of(indices.begin(), indices.end(), [&](std::size_t visibleIndex)
                {
                    return HaveSameInputs(simulations[i], simulations[visibleIndex]);
                });
            if (!duplicate)
                indices.push_back(i);
        }
        return indices;
    }

    std::size_t DrawStatisticsTable(
        const std::vector<InvestSimulationResult>& simulations,
        const std::vector<std::size_t>& visibleIndices,
        std::vector<bool>& hiddenSimulations)
    {
        constexpr ImGuiTableFlags flags =
            ImGuiTableFlags_Borders
            | ImGuiTableFlags_RowBg
            | ImGuiTableFlags_Resizable
            | ImGuiTableFlags_Reorderable
            | ImGuiTableFlags_ScrollX
            | ImGuiTableFlags_SizingFixedFit;

        if (!ImGui::BeginTable("##investment-statistics", static_cast<int>(StatisticColumns.size()), flags))
            return std::numeric_limits<std::size_t>::max();

        for (const StatisticColumn& column : StatisticColumns)
            ImGui::TableSetupColumn(column.name);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        for (std::size_t i = 0; i < StatisticColumns.size(); ++i)
        {
            ImGui::TableSetColumnIndex(static_cast<int>(i));
            ImGui::TableHeader(StatisticColumns[i].name);
            if (ImGui::IsItemHovered())
            {
                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
                ImGui::TextWrapped("%s", StatisticColumns[i].description);
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
        }

        std::size_t indexToDelete = std::numeric_limits<std::size_t>::max();
        for (std::size_t row = 0; row < visibleIndices.size(); ++row)
        {
            const std::size_t sourceIndex = visibleIndices[row];
            const InvestSimulationResult& simulation = simulations[sourceIndex];
            ImGui::TableNextRow();
            int column = 0;
            ImGui::TableSetColumnIndex(column++);
            ImGui::PushID(static_cast<int>(sourceIndex));
            const std::string rowLabel = hiddenSimulations[sourceIndex]
                ? simulation.name + " (masquée des graphiques)"
                : simulation.name;
            ImGui::Selectable(rowLabel.c_str(), false, ImGuiSelectableFlags_SpanAllColumns);
            if (ImGui::BeginPopupContextItem("##simulation-options"))
            {
                if (ImGui::MenuItem("Copier les statistiques"))
                {
                    const std::string text = BuildStatisticsClipboardText(simulation);
                    ImGui::SetClipboardText(text.c_str());
                }
                if (ImGui::MenuItem(hiddenSimulations[sourceIndex]
                        ? "Réafficher dans les graphiques"
                        : "Cacher dans les graphiques"))
                    hiddenSimulations[sourceIndex] = !hiddenSimulations[sourceIndex];
                if (ImGui::MenuItem("Supprimer cette simulation"))
                    indexToDelete = sourceIndex;
                ImGui::EndPopup();
            }
            ImGui::PopID();
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.initialCapital).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%.4f%%", simulation.annualRatePercent);
            ImGui::TableSetColumnIndex(column++);
            ImGui::TextUnformatted(simulation.flatTax ? "Oui" : "Non");
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%.6f", simulation.durationSeconds / SecondsPerYear);
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.finalCapital).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.totalContributions).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.totalAdditionalContributions).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.totalInterest).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%.8f%%", simulation.returnOnContributionsPercent);
            ImGui::TableSetColumnIndex(column++);
            if (simulation.hasAnnualizedReturn)
                ImGui::Text("%.8f%%", simulation.annualizedReturnPercent);
            else
                ImGui::TextUnformatted("N/D (apports)");
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%llu", static_cast<unsigned long long>(simulation.incomePaymentCount));
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.averageIncome).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.minimumIncome).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.maximumIncome).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.incomeStandardDeviation).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.lastIncome).c_str());
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%llu", static_cast<unsigned long long>(simulation.contributionPaymentCount));
            ImGui::TableSetColumnIndex(column++);
            ImGui::Text("%s €", FormatMoney(simulation.averageContribution).c_str());
            ImGui::TableSetColumnIndex(column);
            ImGui::Text("%s €", FormatMoney(simulation.maximumContribution).c_str());
        }

        ImGui::EndTable();
        return indexToDelete;
    }

    struct CurveHoverInfo
    {
        bool valid = false;
        double distanceSquared = 144.0;
        double elapsedYears = 0.0;
        double value = 0.0;
        ImVec4 color{};
        std::string label;
    };

    bool DrawTimeSeries(
        const std::vector<InvestSimulationResult>& simulations,
        const std::vector<std::size_t>& visibleIndices,
        const std::vector<InvestDashboardMarker>& markers,
        bool showCapital,
        bool showContributions,
        bool showInterest,
        bool showCapitalWithoutAdditions,
        bool showContributionsWithoutAdditions,
        bool showInterestWithoutAdditions,
        bool showEventFlows,
        bool showContributionFlows,
        bool showIncomeWithoutAdditions,
        bool showAllAtCursor,
        bool logX,
        bool logY,
        bool equalAxes,
        bool resetView,
        float plotHeight)
    {
        const ImPlotFlags plotFlags = equalAxes ? ImPlotFlags_Equal : ImPlotFlags_None;
        if (!ImPlot::BeginPlot(
                "Évolution du capital##investment-timeline", ImVec2(-1, plotHeight), plotFlags))
            return false;

        ImPlot::SetupAxes("Temps écoulé (années)", "Montant (€)");
        ImPlot::SetupAxisScale(ImAxis_X1, logX ? ImPlotScale_Log10 : ImPlotScale_Linear);
        ImPlot::SetupAxisScale(ImAxis_Y1, logY ? ImPlotScale_Log10 : ImPlotScale_Linear);
        ImPlot::SetupLegend(ImPlotLocation_NorthEast);

        if (resetView)
        {
            double maxElapsedYears = 0.0;
            double maxAmount = 0.0;
            for (std::size_t index : visibleIndices)
            {
                const auto& simulation = simulations[index];
                maxElapsedYears = std::max(maxElapsedYears, simulation.durationSeconds / SecondsPerYear);
                for (const InvestDataPoint& point : simulation.timeline)
                {
                    if (showCapital)
                        maxAmount = std::max(maxAmount, point.totalCapital);
                    if (showContributions)
                        maxAmount = std::max(maxAmount, point.totalContributions);
                    if (showInterest)
                        maxAmount = std::max(maxAmount, point.accumulatedInterest);
                    if (showCapitalWithoutAdditions)
                        maxAmount = std::max(maxAmount, point.totalCapitalWithoutAdditionalContributions);
                    if (showContributionsWithoutAdditions)
                        maxAmount = std::max(
                            maxAmount, point.totalContributionsWithoutAdditionalContributions);
                    if (showInterestWithoutAdditions)
                        maxAmount = std::max(
                            maxAmount, point.accumulatedInterestWithoutAdditionalContributions);
                    if (showEventFlows)
                        maxAmount = std::max(maxAmount, point.incomeAtEvent);
                    if (showContributionFlows)
                        maxAmount = std::max(maxAmount, point.contributionAtEvent);
                    if (showIncomeWithoutAdditions)
                        maxAmount = std::max(
                            maxAmount, point.incomeWithoutAdditionalContributionsAtEvent);
                }
            }
            const double xMaximum = maxElapsedYears > 0.0 ? maxElapsedYears * 1.05 : 1.0;
            const double yMaximum = maxAmount > 0.0 ? maxAmount * 1.05 : 1.0;
            ImPlot::SetupAxesLimits(0.0, xMaximum, 0.0, yMaximum, ImPlotCond_Always);
        }

        const int paletteSize = std::max(1, ImPlot::GetColormapSize());
        std::vector<CurveHoverInfo> hoveredCurves;
        const ImVec2 cursorPosition = ImGui::GetIO().MousePos;
        const ImPlotPoint cursorPlotPosition = ImPlot::GetPlotMousePos();
        const ImPlotRect plotLimits = ImPlot::GetPlotLimits();
        const ImVec2 plotPosition = ImPlot::GetPlotPos();
        const ImVec2 plotSize = ImPlot::GetPlotSize();
        const double plotBottom = plotPosition.y + plotSize.y;
        const bool plotHovered = ImPlot::IsPlotHovered();
        int hoveredMarker = -1;
        double closestMarkerDistance = std::numeric_limits<double>::max();
        bool copyRequested = plotHovered
            && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        for (std::size_t i = 0; i < markers.size(); ++i)
        {
            const double markerTime = markers[i].timeSeconds / SecondsPerYear;
            if (markerTime < plotLimits.X.Min || markerTime > plotLimits.X.Max)
                continue;
            const ImVec4 color = ImPlot::GetColormapColor(
                static_cast<int>((i + 9) % static_cast<std::size_t>(paletteSize)));
            ImPlotSpec markerSpec;
            markerSpec.LineColor = color;
            ImPlot::PlotInfLines(
                ("##saved-time-marker-" + std::to_string(i)).c_str(), &markerTime, 1, markerSpec);
            ImPlot::TagX(markerTime, color, "%s", markers[i].name.c_str());

            const ImVec2 markerPixel = ImPlot::PlotToPixels(markerTime, plotLimits.Y.Max);
            const float hitWidth = std::max(12.0f, ImGui::CalcTextSize(markers[i].name.c_str()).x * 0.5f);
            const double markerDistance = std::abs(cursorPosition.x - markerPixel.x);
            const bool nearMarkerTag =
                markerDistance <= hitWidth
                && cursorPosition.y >= plotPosition.y - 6.0f
                && cursorPosition.y <= plotBottom + 38.0f;
            if (nearMarkerTag && markerDistance < closestMarkerDistance)
            {
                hoveredMarker = static_cast<int>(i);
                closestMarkerDistance = markerDistance;
            }
        }

        const double targetTime = hoveredMarker >= 0
            ? markers[static_cast<std::size_t>(hoveredMarker)].timeSeconds / SecondsPerYear
            : cursorPlotPosition.x;
        for (std::size_t run = 0; run < visibleIndices.size(); ++run)
        {
            const auto& simulation = simulations[visibleIndices[run]];
            if (simulation.timeline.size() < 2)
                continue;

            const auto* first = simulation.timeline.data();
            const int count = static_cast<int>(simulation.timeline.size());
            auto PlotSeries = [&](const char* metric, double InvestDataPoint::*field, int colorOffset)
            {
                const std::string label = simulation.name + " - " + metric;
                const std::string plotLabel = label + "###simulation-"
                    + std::to_string(visibleIndices[run]) + "-series-" + std::to_string(colorOffset);
                ImPlotSpec spec;
                spec.Stride = static_cast<int>(sizeof(InvestDataPoint));
                spec.LineColor = ImPlot::GetColormapColor(
                    static_cast<int>((run * 9 + colorOffset) % static_cast<std::size_t>(paletteSize)));
                ImPlot::PlotLine(plotLabel.c_str(), &first->elapsedYears, &(first->*field), count, spec);

                bool nearCurve = false;
                if (!showAllAtCursor && hoveredMarker < 0 && plotHovered)
                {
                    if (cursorPlotPosition.x >= first[0].elapsedYears
                        && cursorPlotPosition.x <= first[count - 1].elapsedYears)
                    {
                        const auto* cursorSegment = std::lower_bound(
                            first, first + count, cursorPlotPosition.x,
                            [](const InvestDataPoint& point, double time)
                            {
                                return point.elapsedYears < time;
                            });
                        const int cursorIndex = static_cast<int>(cursorSegment - first);
                        const int firstSegment = std::max(1, cursorIndex - 2);
                        const int lastSegment = std::min(count - 1, cursorIndex + 2);
                        for (int i = firstSegment; i <= lastSegment; ++i)
                        {
                            const ImVec2 start = ImPlot::PlotToPixels(
                                first[i - 1].elapsedYears, first[i - 1].*field);
                            const ImVec2 end = ImPlot::PlotToPixels(
                                first[i].elapsedYears, first[i].*field);
                            if (!std::isfinite(start.x) || !std::isfinite(start.y)
                                || !std::isfinite(end.x) || !std::isfinite(end.y))
                                continue;

                            const double dx = static_cast<double>(end.x - start.x);
                            const double dy = static_cast<double>(end.y - start.y);
                            const double lengthSquared = dx * dx + dy * dy;
                            const double projection = lengthSquared == 0.0
                                ? 0.0
                                : std::clamp(
                                    ((cursorPosition.x - start.x) * dx
                                        + (cursorPosition.y - start.y) * dy) / lengthSquared,
                                    0.0,
                                    1.0);
                            const double nearestX = start.x + projection * dx;
                            const double nearestY = start.y + projection * dy;
                            const double distanceX = cursorPosition.x - nearestX;
                            const double distanceY = cursorPosition.y - nearestY;
                            const double distanceSquared = distanceX * distanceX + distanceY * distanceY;
                            nearCurve |= distanceSquared < 144.0;
                        }
                    }
                }

                const bool shouldShowValue = hoveredMarker >= 0
                    || (plotHovered && showAllAtCursor)
                    || nearCurve;
                if (!shouldShowValue || targetTime < first[0].elapsedYears
                    || targetTime > first[count - 1].elapsedYears)
                    return;

                InvestDataPoint point;
                if (!GetDataPointAtTime(simulation, targetTime, point))
                    return;
                CurveHoverInfo curve;
                curve.valid = true;
                curve.elapsedYears = targetTime;
                curve.value = point.*field;
                curve.color = spec.LineColor;
                curve.label = label;
                hoveredCurves.push_back(std::move(curve));
            };

            if (showCapital)
                PlotSeries("Capital total avec ajouts", &InvestDataPoint::totalCapital, 0);
            if (showContributions)
                PlotSeries("Apports cumulés avec ajouts", &InvestDataPoint::totalContributions, 1);
            if (showInterest)
                PlotSeries("Intérêts cumulés avec ajouts", &InvestDataPoint::accumulatedInterest, 2);
            if (showCapitalWithoutAdditions)
                PlotSeries("Capital sans ajouts personnels",
                           &InvestDataPoint::totalCapitalWithoutAdditionalContributions, 3);
            if (showContributionsWithoutAdditions)
                PlotSeries("Apports cumulés sans ajouts personnels",
                           &InvestDataPoint::totalContributionsWithoutAdditionalContributions, 4);
            if (showInterestWithoutAdditions)
                PlotSeries("Intérêts sans ajouts personnels",
                           &InvestDataPoint::accumulatedInterestWithoutAdditionalContributions, 5);
            if (showEventFlows)
                PlotSeries("Intérêts versés à l'événement avec ajouts",
                           &InvestDataPoint::incomeAtEvent, 6);
            if (showContributionFlows)
                PlotSeries("Apports personnels à l'événement",
                           &InvestDataPoint::contributionAtEvent, 7);
            if (showIncomeWithoutAdditions)
                PlotSeries("Intérêts par événement sans ajouts personnels",
                           &InvestDataPoint::incomeWithoutAdditionalContributionsAtEvent, 8);
        }

        if (hoveredMarker >= 0)
            copyRequested |= ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        if (hoveredMarker < 0 && showAllAtCursor && plotHovered && hoveredCurves.empty())
        {
            for (std::size_t run = 0; run < visibleIndices.size(); ++run)
            {
                const auto& simulation = simulations[visibleIndices[run]];
                if (!simulation.timeline.empty()
                    && cursorPlotPosition.x >= simulation.timeline.front().elapsedYears
                    && cursorPlotPosition.x <= simulation.timeline.back().elapsedYears)
                {
                    ImPlotSpec markerSpec;
                    markerSpec.LineColor = ImVec4(0.95f, 0.95f, 0.95f, 0.85f);
                    double time = cursorPlotPosition.x;
                    ImPlot::PlotInfLines("##hovered-time-marker", &time, 1, markerSpec);
                    break;
                }
            }
        }
        if (!hoveredCurves.empty())
        {
            ImPlotSpec markerSpec;
            markerSpec.LineColor = hoveredMarker >= 0
                ? ImPlot::GetColormapColor(
                    (hoveredMarker + 9) % std::max(1, ImPlot::GetColormapSize()))
                : ImVec4(0.95f, 0.95f, 0.95f, 0.85f);
            double time = targetTime;
            ImPlot::PlotInfLines("##hovered-time-marker", &time, 1, markerSpec);
        }

        ImPlot::EndPlot();
        if (!hoveredCurves.empty())
        {
            ImGui::BeginTooltip();
            for (std::size_t i = 0; i < hoveredCurves.size(); ++i)
            {
                const CurveHoverInfo& curve = hoveredCurves[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::ColorButton("##hovered-curve-color", curve.color,
                                   ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                                   ImVec2(12, 12));
                ImGui::SameLine();
                ImGui::TextUnformatted(curve.label.c_str());
                ImGui::Text("Temps : %.10g années", curve.elapsedYears);
                ImGui::Text("Valeur : %s €", FormatMoney(curve.value).c_str());
                if (i + 1 < hoveredCurves.size())
                    ImGui::Separator();
                ImGui::PopID();
            }
            ImGui::EndTooltip();
        }
        static bool popupTargetsMarker = false;
        static std::string popupMarkerName;
        static double popupTargetTimeSeconds = 0.0;
        if (copyRequested)
        {
            popupTargetsMarker = hoveredMarker >= 0;
            popupMarkerName = popupTargetsMarker
                ? markers[static_cast<std::size_t>(hoveredMarker)].name
                : std::string{};
            popupTargetTimeSeconds = popupTargetsMarker
                ? markers[static_cast<std::size_t>(hoveredMarker)].timeSeconds
                : cursorPlotPosition.x * SecondsPerYear;
            ImGui::OpenPopup("##curve-copy-popup");
        }
        if (ImGui::BeginPopup("##curve-copy-popup"))
        {
            const std::string menuLabel = popupTargetsMarker
                ? "Copier les données du marqueur '" + popupMarkerName + "'"
                : "Copier les paramètres et les valeurs au temps ciblé";
            if (ImGui::MenuItem(menuLabel.c_str()))
            {
                const std::string text = BuildCurveClipboardText(
                    simulations, visibleIndices, popupTargetTimeSeconds);
                ImGui::SetClipboardText(text.c_str());
            }
            ImGui::EndPopup();
        }
        return true;
    }

    bool DrawComparisonBars(
        const std::vector<InvestSimulationResult>& simulations,
        const std::vector<std::size_t>& visibleIndices,
        bool showFinalCapital,
        bool showContributions,
        bool showInterest,
        bool logY,
        bool resetView,
        float plotHeight)
    {
        if (visibleIndices.empty())
            return false;

        constexpr std::array<const char*, 6> categoryNames = {
            "Capital final avec ajouts",
            "Capital final sans ajouts",
            "Apports totaux avec ajouts",
            "Capital initial sans ajouts",
            "Intérêts avec ajouts",
            "Intérêts sans ajouts"
        };
        const std::array<bool, 6> showCategories = {
            showFinalCapital, showFinalCapital,
            showContributions, showContributions,
            showInterest, showInterest
        };
        std::array<double, 6> categoryPositions{};
        for (std::size_t category = 0; category < categoryPositions.size(); ++category)
            categoryPositions[category] = static_cast<double>(category);

        const double barWidth = 0.8 / static_cast<double>(visibleIndices.size());
        std::vector<std::vector<double>> positions(visibleIndices.size());
        std::vector<std::vector<double>> values(visibleIndices.size());
        for (std::size_t simulationIndex = 0; simulationIndex < visibleIndices.size(); ++simulationIndex)
        {
            const auto& simulation = simulations[visibleIndices[simulationIndex]];
            const std::array<double, 6> simulationValues = {
                simulation.finalCapital,
                simulation.finalCapitalWithoutAdditionalContributions,
                simulation.totalContributions,
                simulation.initialCapital,
                simulation.totalInterest,
                simulation.totalInterestWithoutAdditionalContributions
            };
            const double simulationOffset =
                (static_cast<double>(simulationIndex) - (visibleIndices.size() - 1) * 0.5) * barWidth;
            for (std::size_t category = 0; category < simulationValues.size(); ++category)
            {
                if (!showCategories[category])
                    continue;
                positions[simulationIndex].push_back(categoryPositions[category] + simulationOffset);
                values[simulationIndex].push_back(simulationValues[category]);
            }
        }

        if (!ImPlot::BeginPlot(
                "Comparaison des résultats##investment-bars", ImVec2(-1, plotHeight)))
            return false;

        ImPlot::SetupAxes("Statistique", "Montant (€)");
        ImPlot::SetupAxisTicks(ImAxis_X1, categoryPositions.data(),
                               static_cast<int>(categoryPositions.size()), categoryNames.data(), false);
        ImPlot::SetupAxisScale(ImAxis_Y1, logY ? ImPlotScale_Log10 : ImPlotScale_Linear);
        if (resetView)
        {
            double maxAmount = 0.0;
            for (const auto& simulationValues : values)
            {
                for (double value : simulationValues)
                    maxAmount = std::max(maxAmount, value);
            }
            const double yMaximum = maxAmount > 0.0 ? maxAmount * 1.05 : 1.0;
            ImPlot::SetupAxesLimits(-0.5, 5.5, 0.0, yMaximum, ImPlotCond_Always);
        }

        struct HoveredBar
        {
            const InvestSimulationResult* simulation = nullptr;
            std::size_t category = 0;
            double value = 0.0;
            ImVec4 color{};
        } hoveredBar;
        const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
        const bool plotHovered = ImPlot::IsPlotHovered();
        const int paletteSize = std::max(1, ImPlot::GetColormapSize());
        for (std::size_t simulationIndex = 0; simulationIndex < visibleIndices.size(); ++simulationIndex)
        {
            ImPlotSpec spec;
            spec.LineColor = ImPlot::GetColormapColor(
                static_cast<int>(simulationIndex % static_cast<std::size_t>(paletteSize)));
            spec.FillColor = spec.LineColor;
            const auto& simulation = simulations[visibleIndices[simulationIndex]];
            if (!positions[simulationIndex].empty())
            {
                const std::string plotLabel = simulation.name + "###bar-simulation-"
                    + std::to_string(visibleIndices[simulationIndex]);
                ImPlot::PlotBars(plotLabel.c_str(), positions[simulationIndex].data(),
                                 values[simulationIndex].data(),
                                 static_cast<int>(positions[simulationIndex].size()), barWidth, spec);
            }

            if (!plotHovered)
                continue;
            std::size_t valueIndex = 0;
            for (std::size_t category = 0; category < showCategories.size(); ++category)
            {
                if (!showCategories[category])
                    continue;
                const double x = positions[simulationIndex][valueIndex];
                const double value = values[simulationIndex][valueIndex];
                ++valueIndex;
                if (mouse.x < x - barWidth * 0.5 || mouse.x > x + barWidth * 0.5
                    || mouse.y < 0.0 || mouse.y > value)
                    continue;
                hoveredBar.simulation = &simulation;
                hoveredBar.category = category;
                hoveredBar.value = value;
                hoveredBar.color = spec.FillColor;
            }
        }

        const bool copyRequested = plotHovered
            && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        ImPlot::EndPlot();
        if (hoveredBar.simulation != nullptr)
        {
            const InvestSimulationResult& simulation = *hoveredBar.simulation;
            const bool withoutAdditions = hoveredBar.category == 1
                || hoveredBar.category == 3 || hoveredBar.category == 5;
            ImGui::BeginTooltip();
            ImGui::ColorButton("##hovered-bar-color", hoveredBar.color,
                               ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                               ImVec2(12, 12));
            ImGui::SameLine();
            ImGui::Text("%s - %s", simulation.name.c_str(), categoryNames[hoveredBar.category]);
            ImGui::Text("Valeur représentée : %s €",
                        FormatMoney(hoveredBar.value).c_str());
            ImGui::Separator();
            ImGui::Text("Capital initial : %s €", FormatMoney(simulation.initialCapital).c_str());
            ImGui::Text("Taux annuel : %.4f%%", simulation.annualRatePercent);
            ImGui::Text("Durée : %.6f années", simulation.durationSeconds / SecondsPerYear);
            ImGui::Text("Flat tax : %s", simulation.flatTax ? "Oui" : "Non");
            ImGui::Text("Capital final avec ajouts : %s €", FormatMoney(simulation.finalCapital).c_str());
            ImGui::Text("Capital final sans ajouts : %s €",
                        FormatMoney(simulation.finalCapitalWithoutAdditionalContributions).c_str());
            ImGui::Text("Apports totaux avec ajouts : %s €", FormatMoney(simulation.totalContributions).c_str());
            ImGui::Text("Apports totaux sans ajouts : %s €", FormatMoney(simulation.initialCapital).c_str());
            ImGui::Text("Apports personnels : %s €", FormatMoney(simulation.totalAdditionalContributions).c_str());
            ImGui::Text("Intérêts avec ajouts : %s €", FormatMoney(simulation.totalInterest).c_str());
            ImGui::Text("Intérêts sans ajouts : %s €",
                        FormatMoney(simulation.totalInterestWithoutAdditionalContributions).c_str());
            ImGui::Text("Revenu moyen avec ajouts : %s €", FormatMoney(simulation.averageIncome).c_str());
            ImGui::Text("Revenu moyen sans ajouts : %s €",
                        FormatMoney(simulation.averageIncomeWithoutAdditionalContributions).c_str());
            ImGui::Text("Revenu maximum avec/sans ajouts : %s € / %s €",
                        FormatMoney(simulation.maximumIncome).c_str(),
                        FormatMoney(simulation.maximumIncomeWithoutAdditionalContributions).c_str());
            ImGui::Text("Revenu minimum avec/sans ajouts : %s € / %s €",
                        FormatMoney(simulation.minimumIncome).c_str(),
                        FormatMoney(simulation.minimumIncomeWithoutAdditionalContributions).c_str());
            ImGui::Text("Versements d'intérêts : %llu",
                        static_cast<unsigned long long>(simulation.incomePaymentCount));
            ImGui::TextUnformatted(withoutAdditions
                ? "Scénario sans versements personnels supplémentaires."
                : "Scénario avec les versements personnels configurés.");
            ImGui::EndTooltip();
        }
        if (copyRequested)
            ImGui::OpenPopup("##bar-copy-popup");
        if (ImGui::BeginPopup("##bar-copy-popup"))
        {
            if (ImGui::MenuItem("Copier les paramètres et les statistiques"))
            {
                std::ostringstream output;
                auto AppendBarDetails = [&](const InvestSimulationResult& simulation)
                {
                    AppendSimulationParameters(output, simulation);
                    output << "Capital final avec ajouts : " << FormatMoney(simulation.finalCapital) << " EUR\n"
                           << "Capital final sans ajouts : "
                           << FormatMoney(simulation.finalCapitalWithoutAdditionalContributions) << " EUR\n"
                           << "Apports totaux avec ajouts : "
                           << FormatMoney(simulation.totalContributions) << " EUR\n"
                           << "Apports sans ajouts : " << FormatMoney(simulation.initialCapital) << " EUR\n"
                           << "Interets avec ajouts : " << FormatMoney(simulation.totalInterest) << " EUR\n"
                           << "Interets sans ajouts : "
                           << FormatMoney(simulation.totalInterestWithoutAdditionalContributions) << " EUR\n";
                    AppendDataAtTime(output, simulation, simulation.durationSeconds);
                    output << '\n';
                };
                if (hoveredBar.simulation != nullptr)
                    AppendBarDetails(*hoveredBar.simulation);
                else
                {
                    for (std::size_t index : visibleIndices)
                        AppendBarDetails(simulations[index]);
                }
                const std::string text = output.str();
                ImGui::SetClipboardText(text.c_str());
            }
            ImGui::EndPopup();
        }
        return true;
    }

    bool DrawPieScenario(
        const InvestSimulationResult& simulation,
        const char* plotTitle,
        ImVec2 plotSize,
        bool withoutAdditions,
        bool showInitialCapital,
        bool showAdditionalContributions,
        bool showInterestFromInitialCapital,
        bool showInterestFromAdditions,
        bool resetView)
    {
        constexpr std::array<const char*, 4> allLabels = {
            "Capital initial",
            "Ajouts personnels",
            "Intérêts sur le capital initial",
            "Intérêts générés par les ajouts"
        };
        const std::array<double, 4> allValues = {
            simulation.initialCapital,
            withoutAdditions ? 0.0 : simulation.totalAdditionalContributions,
            simulation.totalInterestWithoutAdditionalContributions,
            withoutAdditions
                ? 0.0
                : std::max(0.0, simulation.totalInterest
                    - simulation.totalInterestWithoutAdditionalContributions)
        };
        const std::array<bool, 4> selected = {
            showInitialCapital,
            showAdditionalContributions && !withoutAdditions,
            showInterestFromInitialCapital,
            showInterestFromAdditions && !withoutAdditions
        };
        std::array<double, 4> percentages{};
        double total = 0.0;
        for (std::size_t i = 0; i < allValues.size(); ++i)
        {
            if (selected[i] && allValues[i] > 0.0)
                total += allValues[i];
        }

        if (selected[0])
        {
            const double initialCapitalShare = total > 0.0
                ? allValues[0] / total * 100.0
                : 0.0;
            ImGui::Text("Capital initial : %s € (%.2f%% de la répartition affichée)",
                        FormatMoney(allValues[0]).c_str(), initialCapitalShare);
        }

        if (total <= 0.0)
        {
            ImGui::TextUnformatted("Aucune valeur positive à représenter avec les filtres actuels.");
            return false;
        }

        for (std::size_t i = 0; i < allValues.size(); ++i)
        {
            if (selected[i] && allValues[i] > 0.0)
                percentages[i] = allValues[i] / total * 100.0;
        }

        int hoveredSlice = -1;
        ImVec4 hoveredSliceColor{};
        const double pieCenter = 0.5;
        const double pieRadius = 0.42;
        constexpr double TwoPi = 6.28318530717958647692;
        if (ImPlot::BeginPlot(plotTitle, plotSize, ImPlotFlags_Equal))
        {
            ImPlot::SetupAxes(nullptr, nullptr,
                              ImPlotAxisFlags_NoDecorations,
                              ImPlotAxisFlags_NoDecorations);
            ImPlot::SetupAxesLimits(0.0, 1.0, 0.0, 1.0,
                                    resetView ? ImPlotCond_Always : ImPlotCond_Once);
            ImPlot::SetupLegend(ImPlotLocation_NorthEast);
            if (ImPlot::IsPlotHovered())
            {
                const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
                const double dx = mouse.x - pieCenter;
                const double dy = mouse.y - pieCenter;
                if (dx * dx + dy * dy <= pieRadius * pieRadius)
                {
                    double angle = std::atan2(dy, dx) - 0.5 * 3.14159265358979323846;
                    if (angle < 0.0)
                        angle += TwoPi;
                    double accumulatedAngle = 0.0;
                    for (std::size_t i = 0; i < allValues.size(); ++i)
                    {
                        accumulatedAngle += percentages[i] / 100.0 * TwoPi;
                        if (percentages[i] > 0.0 && angle <= accumulatedAngle)
                        {
                            hoveredSlice = static_cast<int>(i);
                            break;
                        }
                    }
                }
            }
            for (std::size_t i = 0; i < allValues.size(); ++i)
                ImPlot::HideNextItem(
                    !selected[i] || (allValues[i] <= 0.0 && i != 0), ImPlotCond_Always);
            ImPlotSpec pieSpec;
            pieSpec.Flags = ImPlotPieChartFlags_IgnoreHidden;
            ImPlot::PlotPieChart(allLabels.data(), percentages.data(),
                                 static_cast<int>(allLabels.size()), pieCenter, pieCenter,
                                 pieRadius, "%.2f%%", 90.0, pieSpec);
            if (hoveredSlice >= 0)
                hoveredSliceColor = ImPlot::GetColormapColor(hoveredSlice);
            const bool copyRequested = ImPlot::IsPlotHovered()
                && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
            ImPlot::EndPlot();
            if (hoveredSlice >= 0)
            {
                ImGui::BeginTooltip();
                ImGui::ColorButton("##hovered-pie-color", hoveredSliceColor,
                                   ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                                   ImVec2(12, 12));
                ImGui::SameLine();
                ImGui::TextUnformatted(allLabels[hoveredSlice]);
                ImGui::Text("Valeur : %s €", FormatMoney(allValues[hoveredSlice]).c_str());
                ImGui::Text("Part : %.2f%%", percentages[hoveredSlice]);
                ImGui::EndTooltip();
            }
            if (copyRequested)
                ImGui::OpenPopup(withoutAdditions
                    ? "##pie-copy-without-popup"
                    : "##pie-copy-with-popup");
            if (ImGui::BeginPopup(withoutAdditions
                    ? "##pie-copy-without-popup"
                    : "##pie-copy-with-popup"))
            {
                if (ImGui::MenuItem("Copier les paramètres et les valeurs"))
                {
                    const char* scenario = withoutAdditions
                        ? "Camembert : scénario sans ajouts personnels.\n"
                        : "Camembert : scénario avec ajouts personnels.\n";
                    std::ostringstream details;
                    details << scenario;
                    for (std::size_t i = 0; i < allValues.size(); ++i)
                    {
                        if (selected[i])
                            details << allLabels[i] << " : " << FormatMoney(allValues[i])
                                    << " EUR (" << FormatNumberToTextString(percentages[i], 8)
                                    << " %)\n";
                    }
                    const std::string text = BuildSimulationClipboardText(
                        simulation, details.str(), simulation.durationSeconds);
                    ImGui::SetClipboardText(text.c_str());
                }
                ImGui::EndPopup();
            }
            return true;
        }
        return false;
    }

    void DrawPieChart(
        const std::vector<InvestSimulationResult>& simulations,
        const std::vector<std::size_t>& visibleIndices,
        int& selectedSimulation,
        bool showInitialCapital,
        bool showAdditionalContributions,
        bool showInterestFromInitialCapital,
        bool showInterestFromAdditions,
        bool& resetWithAdditions,
        bool& resetWithoutAdditions,
        float& withAdditionsHeight,
        float& withoutAdditionsHeight)
    {
        if (visibleIndices.empty())
            return;

        selectedSimulation = std::clamp(
            selectedSimulation, 0, static_cast<int>(visibleIndices.size()) - 1);
        const auto& simulation = simulations[visibleIndices[static_cast<std::size_t>(selectedSimulation)]];
        if (ImGui::BeginCombo("Simulation##pie-source", simulation.name.c_str()))
        {
            for (std::size_t i = 0; i < visibleIndices.size(); ++i)
            {
                const bool selected = static_cast<int>(i) == selectedSimulation;
                ImGui::PushID(static_cast<int>(visibleIndices[i]));
                if (ImGui::Selectable(simulations[visibleIndices[i]].name.c_str(), selected))
                    selectedSimulation = static_cast<int>(i);
                if (selected)
                    ImGui::SetItemDefaultFocus();
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        const auto& selectedSimulationData =
            simulations[visibleIndices[static_cast<std::size_t>(selectedSimulation)]];
        const float plotWidth = std::max(
            1.0f, (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);

        ImGui::BeginGroup();
        ImGui::SetNextItemWidth(160.0f);
        ImGui::DragFloat("Hauteur avec ajouts##pie-height-with", &withAdditionsHeight,
                         1.0f, 200.0f, 1200.0f, "%.0f px");
        if (ImGui::Button("Réinitialiser la vue##pie-with-reset"))
            resetWithAdditions = true;
        const std::string withTitle =
            "Avec ajouts - " + selectedSimulationData.name + "###investment-pie-with";
        const bool withViewDrawn = DrawPieScenario(
            selectedSimulationData, withTitle.c_str(),
            ImVec2(plotWidth, withAdditionsHeight), false, showInitialCapital,
            showAdditionalContributions, showInterestFromInitialCapital,
            showInterestFromAdditions, resetWithAdditions);
        if (withViewDrawn)
            resetWithAdditions = false;
        ImGui::EndGroup();

        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::SetNextItemWidth(160.0f);
        ImGui::DragFloat("Hauteur sans ajouts##pie-height-without", &withoutAdditionsHeight,
                         1.0f, 200.0f, 1200.0f, "%.0f px");
        if (ImGui::Button("Réinitialiser la vue##pie-without-reset"))
            resetWithoutAdditions = true;
        const std::string withoutTitle =
            "Sans ajouts personnels - " + selectedSimulationData.name
            + "###investment-pie-without";
        const bool withoutViewDrawn = DrawPieScenario(
            selectedSimulationData, withoutTitle.c_str(),
            ImVec2(plotWidth, withoutAdditionsHeight), true, showInitialCapital,
            showAdditionalContributions, showInterestFromInitialCapital,
            showInterestFromAdditions, resetWithoutAdditions);
        if (withoutViewDrawn)
            resetWithoutAdditions = false;
        ImGui::EndGroup();
    }
}

void InvestDashboard::AddSimulation(InvestSimulationResult result, std::string name)
{
    if (name.empty())
    {
        do
        {
            name = "Simulation " + std::to_string(nextSimulationNumber_++);
        } while (std::any_of(simulations_.begin(), simulations_.end(), [&](const auto& simulation)
        {
            return simulation.name == name;
        }));
    }
    result.name = std::move(name);
    simulations_.push_back(std::move(result));
    hiddenSimulations_.push_back(false);
}

void InvestDashboard::Draw(bool* open, bool unitsOnSameLine)
{
    if (open == nullptr || !*open)
        return;

    static bool showCapital = true;
    static bool showContributions = true;
    static bool showInterest = true;
    static bool showCapitalWithoutAdditions = true;
    static bool showContributionsWithoutAdditions = true;
    static bool showInterestWithoutAdditions = true;
    static bool showEventFlows = false;
    static bool showContributionFlows = false;
    static bool showIncomeWithoutAdditions = false;
    static bool timeLogX = false;
    static bool timeLogY = false;
    static bool equalTimeAxes = false;
    static bool showAllAtCursor = true;
    static bool resetTimeView = false;
    static float timeChartHeight = 380.0f;
    static bool barsShowFinalCapital = true;
    static bool barsShowContributions = true;
    static bool barsShowInterest = true;
    static bool barsLogY = false;
    static bool resetBarsView = false;
    static float barsChartHeight = 330.0f;
    static bool resetPieWithView = false;
    static bool resetPieWithoutView = false;
    static float pieWithChartHeight = 380.0f;
    static float pieWithoutChartHeight = 380.0f;
    static bool hideDuplicates = false;
    static bool pieShowInitialCapital = true;
    static bool pieShowAdditionalContributions = true;
    static bool pieShowInterestFromInitialCapital = true;
    static bool pieShowInterestFromAdditions = true;
    static int selectedPieSimulation = 0;

    ImGui::SetNextWindowSize(ImVec2(1250, 900), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Dashboard de simulation d'investissement", open))
    {
        ImGui::End();
        return;
    }

    ImGui::Text("Simulations enregistrées : %zu", simulations_.size());
    ImGui::SameLine();
    if (ImGui::Button("Effacer l'historique"))
    {
        simulations_.clear();
        hiddenSimulations_.clear();
        selectedPieSimulation = 0;
    }

    if (simulations_.empty())
    {
        ImGui::Separator();
        ImGui::TextWrapped("Lancez une simulation avec « Faire la simulation ! » pour ajouter ses données, "
                           "ses statistiques et son historique aux graphiques.");
        ImGui::End();
        return;
    }

    std::vector<std::size_t> historyIndices =
        GetVisibleSimulationIndices(simulations_, hideDuplicates);
    std::vector<std::size_t> visibleIndices =
        GetVisibleSimulationIndices(simulations_, hideDuplicates, &hiddenSimulations_);
    ImGui::Checkbox("Masquer les simulations aux paramètres identiques", &hideDuplicates);
    ImGui::TextDisabled("Simulations affichées : %zu / %zu",
                        visibleIndices.size(), simulations_.size());
    ImGui::TextDisabled("Redimensionnez les panneaux par leur bord et ajustez la hauteur de chaque graphique.");

    if (BeginResizableSection("##investment-statistics-panel", 300.0f))
    {
        if (ImGui::CollapsingHeader(
                "Statistiques détaillées par simulation", ImGuiTreeNodeFlags_DefaultOpen))
        {
            const std::size_t indexToDelete =
                DrawStatisticsTable(simulations_, historyIndices, hiddenSimulations_);
            if (indexToDelete < simulations_.size())
            {
                simulations_.erase(simulations_.begin() + static_cast<std::ptrdiff_t>(indexToDelete));
                hiddenSimulations_.erase(
                    hiddenSimulations_.begin() + static_cast<std::ptrdiff_t>(indexToDelete));
                selectedPieSimulation = 0;
            }
            historyIndices = GetVisibleSimulationIndices(simulations_, hideDuplicates);
            visibleIndices = GetVisibleSimulationIndices(
                simulations_, hideDuplicates, &hiddenSimulations_);
        }
    }
    ImGui::EndChild();

    if (BeginResizableSection("##investment-timeseries-panel", 540.0f))
    {
        if (ImGui::CollapsingHeader("Courbes temporelles", ImGuiTreeNodeFlags_DefaultOpen))
        {
            DrawMetricCheckbox("Capital total", &showCapital);
            DrawMetricCheckbox("Apports cumulés", &showContributions);
            DrawMetricCheckbox("Intérêts cumulés", &showInterest);
            ImGui::NewLine();
            DrawMetricCheckbox("Capital sans ajouts", &showCapitalWithoutAdditions);
            DrawMetricCheckbox("Apports cumulés sans ajouts", &showContributionsWithoutAdditions);
            ImGui::NewLine();
            DrawMetricCheckbox("Intérêts sans ajouts", &showInterestWithoutAdditions);
            ImGui::NewLine();
            DrawMetricCheckbox("Intérêts par événement", &showEventFlows);
            DrawMetricCheckbox("Apports par événement", &showContributionFlows);
            ImGui::NewLine();
            DrawMetricCheckbox("Intérêts par événement sans ajouts", &showIncomeWithoutAdditions);
            ImGui::NewLine();
            ImGui::Checkbox("Axe X logarithmique", &timeLogX);
            ImGui::SameLine();
            ImGui::Checkbox("Axe Y logarithmique", &timeLogY);
            ImGui::SameLine();
            ImGui::Checkbox("Échelles orthogonales", &equalTimeAxes);
            ImGui::Checkbox("Afficher toutes les courbes sur la verticale", &showAllAtCursor);
            ImGui::SameLine();
            if (ImGui::Button("Réinitialiser la vue des courbes"))
            {
                resetTimeView = true;
                timeLogX = false;
                timeLogY = false;
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Recentre les axes autour de l'origine et désactive les échelles logarithmiques.");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(160.0f);
            ImGui::DragFloat("Hauteur du graphique##timeseries-height", &timeChartHeight,
                             1.0f, 200.0f, 1200.0f, "%.0f px");

            ImGui::Separator();
            ImGui::InputText("Nom du marqueur", markerInputName_, sizeof(markerInputName_));
            double maximumMarkerTime = 0.0;
            for (std::size_t index : visibleIndices)
                maximumMarkerTime = std::max(maximumMarkerTime, simulations_[index].durationSeconds);
            DurationInput::Draw("##marker-duration", markerInputSeconds_, 0.0,
                                unitsOnSameLine, std::max(1.0, maximumMarkerTime));
            if (ImGui::Button("Ajouter le marqueur")
                && markerInputName_[0] != '\0')
            {
                markers_.push_back({markerInputName_, markerInputSeconds_});
                markerInputName_[0] = '\0';
                markerInputSeconds_ = 0.0;
            }
            for (std::size_t i = 0; i < markers_.size(); ++i)
            {
                ImGui::PushID(static_cast<int>(i));
                ImGui::Text("%s — %.8g secondes", markers_[i].name.c_str(), markers_[i].timeSeconds);
                ImGui::SameLine();
                if (ImGui::SmallButton("Supprimer"))
                {
                    markers_.erase(markers_.begin() + static_cast<std::ptrdiff_t>(i));
                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }
            ImGui::TextDisabled("Glisser = déplacer; molette = zoomer; double-clic = ajuster. "
                                "Survolez un repère pour lire toutes les séries à cet instant.");
            if (DrawTimeSeries(
                    simulations_, visibleIndices, markers_, showCapital, showContributions, showInterest,
                showCapitalWithoutAdditions, showContributionsWithoutAdditions,
                showInterestWithoutAdditions, showEventFlows, showContributionFlows,
                showIncomeWithoutAdditions, showAllAtCursor, timeLogX, timeLogY, equalTimeAxes,
                resetTimeView, timeChartHeight))
                resetTimeView = false;
        }
    }
    ImGui::EndChild();

    if (BeginResizableSection("##investment-bars-panel", 430.0f))
    {
        if (ImGui::CollapsingHeader("Comparaison en bâtons", ImGuiTreeNodeFlags_DefaultOpen))
        {
            DrawMetricCheckbox("Capital final avec/sans ajouts", &barsShowFinalCapital);
            DrawMetricCheckbox("Apports avec/sans ajouts", &barsShowContributions);
            ImGui::NewLine();
            DrawMetricCheckbox("Intérêts avec/sans ajouts", &barsShowInterest);
            ImGui::NewLine();
            ImGui::Checkbox("Axe Y logarithmique##bars", &barsLogY);
            ImGui::SameLine();
            if (ImGui::Button("Réinitialiser la vue des bâtons"))
            {
                resetBarsView = true;
                barsLogY = false;
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(160.0f);
            ImGui::DragFloat("Hauteur du graphique##bars-height", &barsChartHeight,
                             1.0f, 200.0f, 1200.0f, "%.0f px");
            if (DrawComparisonBars(
                    simulations_, visibleIndices, barsShowFinalCapital,
                    barsShowContributions, barsShowInterest, barsLogY, resetBarsView,
                    barsChartHeight))
                resetBarsView = false;
        }
    }
    ImGui::EndChild();

    if (BeginResizableSection("##investment-pie-panel", 460.0f))
    {
        if (ImGui::CollapsingHeader("Répartition en camembert", ImGuiTreeNodeFlags_DefaultOpen))
        {
            DrawMetricCheckbox("Capital initial##pie", &pieShowInitialCapital);
            DrawMetricCheckbox("Ajouts##pie", &pieShowAdditionalContributions);
            ImGui::NewLine();
            DrawMetricCheckbox("Intérêts sur capital initial##pie", &pieShowInterestFromInitialCapital);
            DrawMetricCheckbox("Intérêts générés par les ajouts##pie", &pieShowInterestFromAdditions);
            ImGui::NewLine();
            DrawPieChart(simulations_, visibleIndices, selectedPieSimulation, pieShowInitialCapital,
                         pieShowAdditionalContributions, pieShowInterestFromInitialCapital,
                         pieShowInterestFromAdditions,
                         resetPieWithView, resetPieWithoutView,
                         pieWithChartHeight, pieWithoutChartHeight);
        }
    }
    ImGui::EndChild();

    ImGui::End();
}
