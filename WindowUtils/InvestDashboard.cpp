#include "InvestDashboard.h"

#include "DurationInput.h"
#include "FormatNumber.h"
#include "imguiCustom.h"
#include "imgui.h"
#include "implot.h"
#include "implot_internal.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>

namespace
{
    constexpr double SecondsPerYear = 365.0 * 24.0 * 60.0 * 60.0;
    constexpr std::size_t GlobalComparisonVariantsPerSimulation = 3;
    constexpr std::array<const char*, 3> AdditionComparisonLabels = {
        "Ajouts du début jusqu'à la fin demandée",
        "Ajouts du début demandé jusqu'à la fin",
        "Ajouts du début à la fin"
    };
    constexpr std::array<const char*, 3> AdditionComparisonFilterLabels = {
        "Début → fin demandée",
        "Début demandé → fin",
        "Début → fin"
    };
    using SimulationReferences = std::vector<const InvestSimulationResult*>;

    std::string FormatMoney(double value)
    {
        return FormatNumberToTextString(value, 8);
    }

    bool IsDefaultMarkerName(const std::string& name)
    {
        constexpr char prefix[] = "Marqueur ";
        constexpr std::size_t prefixLength = sizeof(prefix) - 1;
        if (name.size() <= prefixLength || name.compare(0, prefixLength, prefix) != 0)
            return false;

        return std::all_of(name.begin() + static_cast<std::ptrdiff_t>(prefixLength),
                           name.end(), [](char character)
        {
            return character >= '0' && character <= '9';
        });
    }

    std::string MakeDefaultMarkerName(const std::vector<InvestDashboardMarker>& markers)
    {
        const std::size_t defaultCount = static_cast<std::size_t>(std::count_if(
            markers.begin(), markers.end(), [](const InvestDashboardMarker& marker)
            {
                return IsDefaultMarkerName(marker.name);
            }));
        std::size_t number = defaultCount + 1;
        std::string name;
        do
        {
            name = "Marqueur " + std::to_string(number++);
        } while (std::any_of(markers.begin(), markers.end(), [&](const InvestDashboardMarker& marker)
        {
            return marker.name == name;
        }));
        return name;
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
               << "Echeanciers de revenus (intervalle, debut, duree, secondes) :";
        for (const InvestIncomeSchedule& schedule : simulation.incomeSchedules)
        {
            output << " (" << FormatNumberToTextString(schedule.intervalSeconds, 8)
                   << ", " << (schedule.startAtSimulationStart
                        ? "debut simulation"
                        : FormatNumberToTextString(schedule.startDelaySeconds, 8))
                   << ", " << (schedule.endAtSimulationEnd
                        ? "fin simulation"
                        : FormatNumberToTextString(schedule.endDelaySeconds, 8))
                   << ')';
        }
        output << '\n' << "Echeanciers d'ajouts (intervalle, montant, debut, duree) :";
        for (const InvestAdditionSchedule& schedule : simulation.additionSchedules)
        {
            output << " (" << FormatNumberToTextString(schedule.intervalSeconds, 8)
                   << ", " << FormatMoney(schedule.amount)
                   << ", " << (schedule.startAtSimulationStart
                        ? "debut simulation"
                        : FormatNumberToTextString(schedule.startDelaySeconds, 8))
                   << ", " << (schedule.endAtSimulationEnd
                        ? "fin simulation"
                        : FormatNumberToTextString(schedule.endDelaySeconds, 8))
                   << ')';
        }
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
        const SimulationReferences& simulations,
        const std::vector<std::size_t>& visibleIndices,
        double elapsedSeconds)
    {
        std::ostringstream output;
        output << "Comparaison des courbes au temps cible\n\n";
        for (std::size_t index : visibleIndices)
        {
            const InvestSimulationResult& simulation = *simulations[index];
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

    std::string BuildAllStatisticsClipboardText(
        const std::vector<InvestSimulationResult>& simulations)
    {
        std::ostringstream output;
        output << "Statistiques de toutes les simulations\n\n";
        for (const InvestSimulationResult& simulation : simulations)
        {
            output << BuildStatisticsClipboardText(simulation) << "\n";
        }
        return output.str();
    }

    bool DrawMetricCheckbox(const char* label, bool* value)
    {
        const bool changed = ImGui::Checkbox(label, value);
        ImGui::SameLine();
        return changed;
    }

    void DrawAdditionComparisonFilters(
        const char* id,
        std::array<bool, 3>& showAdditionComparisons)
    {
        ImGui::TextUnformatted("Comparer les calendriers d'ajouts :");
        ImGui::PushID(id);
        for (std::size_t i = 0; i < showAdditionComparisons.size(); ++i)
        {
            if (i > 0)
                ImGui::SameLine();
            ImGui::Checkbox(
                AdditionComparisonFilterLabels[i], &showAdditionComparisons[i]);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", AdditionComparisonLabels[i]);
        }
        ImGui::PopID();
    }

    void DrawSectionContextMenu(
        const char* id,
        bool& fitContent,
        ImGuiPopupFlags popupFlags =
            ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)
    {
        if (ImGui::BeginPopupContextWindow(id, popupFlags))
        {
            ImGui::Checkbox("Fit size to content", &fitContent);
            ImGui::EndPopup();
        }
    }

    bool DrawSectionHeader(const char* label, bool& expanded)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4.0f);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3.0f);
        expanded = ImGui::CollapsingHeader(
            label, expanded ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None);
        return expanded;
    }

    bool BeginResizableSection(
        const char* id, float initialHeight, bool fitContent, bool expanded)
    {
        static std::unordered_map<std::string, ImVec2> expandedSizes;
        const float headerHeight = ImGui::GetFrameHeightWithSpacing()
            + 2.0f * ImGui::GetStyle().WindowPadding.y + 6.0f;
        if (!expanded)
        {
            return ImGui::BeginChild(
                id, ImVec2(-std::numeric_limits<float>::min(), headerHeight),
                ImGuiChildFlags_None);
        }

        const float maxSize = std::numeric_limits<float>::max();
        ImGui::SetNextWindowSizeConstraints(ImVec2(500.0f, 160.0f), ImVec2(maxSize, maxSize));
        if (!fitContent)
        {
            const auto savedSize = expandedSizes.find(id);
            if (savedSize != expandedSizes.end())
                ImGui::SetNextWindowSize(savedSize->second, ImGuiCond_Always);
        }
        const ImGuiChildFlags flags = fitContent
            ? ImGuiChildFlags_Borders
                | ImGuiChildFlags_AutoResizeX
                | ImGuiChildFlags_AutoResizeY
            : ImGuiChildFlags_Borders
                | ImGuiChildFlags_ResizeX
                | ImGuiChildFlags_ResizeY;
        const bool visible = ImGui::BeginChild(
            id,
            fitContent ? ImVec2(0.0f, 0.0f)
                       : ImVec2(-std::numeric_limits<float>::min(), initialHeight),
            flags);
        if (!fitContent)
            expandedSizes[id] = ImGui::GetWindowSize();
        return visible;
    }

    bool BeginResizableChart(const char* id, ImVec2 initialSize, bool fitParentContent)
    {
        struct ResizeState
        {
            ImVec2 size{};
            ImVec2 offset{};
            bool initialized = false;
            bool applySize = false;
        };
        static std::unordered_map<std::string, ResizeState> resizeStates;
        ResizeState& resizeState = resizeStates[id];
        if (!resizeState.initialized)
        {
            resizeState.size = initialSize;
            resizeState.initialized = true;
        }
        if (fitParentContent)
            resizeState.offset = ImVec2(0.0f, 0.0f);

        const ImVec2 layoutPosition = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(
            ImVec2(layoutPosition.x + resizeState.offset.x,
                   layoutPosition.y + resizeState.offset.y));
        if (resizeState.applySize)
        {
            ImGui::SetNextWindowSize(resizeState.size, ImGuiCond_Always);
            resizeState.applySize = false;
        }
        const float maxSize = std::numeric_limits<float>::max();
        ImGui::SetNextWindowSizeConstraints(ImVec2(240.0f, 180.0f), ImVec2(maxSize, maxSize));
        const bool visible = ImGui::BeginChild(
            id, initialSize,
            ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX | ImGuiChildFlags_ResizeY);
        if (!visible)
            return false;

        resizeState.size = ImGui::GetWindowSize();
        const ImVec2 windowPosition = ImGui::GetWindowPos();
        const ImVec2 savedCursor = ImGui::GetCursorScreenPos();
        const float gripSize = 6.0f;
        ImGui::PushID(id);
        ImGui::SetCursorScreenPos(ImVec2(windowPosition.x + 16.0f, windowPosition.y + 8.0f));
        ImGui::InvisibleButton("##resize-top", ImVec2(std::max(1.0f, resizeState.size.x - 24.0f), gripSize));
        const bool resizeTop = ImGui::IsItemActive();
        const bool hoverTop = ImGui::IsItemHovered();
        if (resizeTop)
        {
            const float heightDelta = -ImGui::GetIO().MouseDelta.y;
            const float newHeight = std::max(180.0f, resizeState.size.y + heightDelta);
            const float appliedDelta = newHeight - resizeState.size.y;
            resizeState.size.y = newHeight;
            if (!fitParentContent)
                resizeState.offset.y -= appliedDelta;
            resizeState.applySize = true;
        }
        if (resizeTop || hoverTop)
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);

        ImGui::SetCursorScreenPos(ImVec2(windowPosition.x + 8.0f, windowPosition.y + 16.0f));
        ImGui::InvisibleButton("##resize-left", ImVec2(gripSize, std::max(1.0f, resizeState.size.y - 24.0f)));
        const bool resizeLeft = ImGui::IsItemActive();
        const bool hoverLeft = ImGui::IsItemHovered();
        if (resizeLeft)
        {
            const float widthDelta = -ImGui::GetIO().MouseDelta.x;
            const float newWidth = std::max(240.0f, resizeState.size.x + widthDelta);
            const float appliedDelta = newWidth - resizeState.size.x;
            resizeState.size.x = newWidth;
            if (!fitParentContent)
                resizeState.offset.x -= appliedDelta;
            resizeState.applySize = true;
        }
        if (resizeLeft || hoverLeft)
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        ImGui::SetCursorScreenPos(
            ImVec2(windowPosition.x + resizeState.size.x - 14.0f,
                   windowPosition.y + 16.0f));
        ImGui::InvisibleButton(
            "##resize-right", ImVec2(gripSize, std::max(1.0f, resizeState.size.y - 24.0f)));
        const bool resizeRight = ImGui::IsItemActive();
        const bool hoverRight = ImGui::IsItemHovered();
        if (resizeRight)
        {
            resizeState.size.x = std::max(
                240.0f, resizeState.size.x + ImGui::GetIO().MouseDelta.x);
            resizeState.applySize = true;
        }
        if (resizeRight || hoverRight)
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

        ImGui::SetCursorScreenPos(
            ImVec2(windowPosition.x + 16.0f,
                   windowPosition.y + resizeState.size.y - 14.0f));
        ImGui::InvisibleButton(
            "##resize-bottom", ImVec2(std::max(1.0f, resizeState.size.x - 24.0f), gripSize));
        const bool resizeBottom = ImGui::IsItemActive();
        const bool hoverBottom = ImGui::IsItemHovered();
        if (resizeBottom)
        {
            resizeState.size.y = std::max(
                180.0f, resizeState.size.y + ImGui::GetIO().MouseDelta.y);
            resizeState.applySize = true;
        }
        if (resizeBottom || hoverBottom)
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);

        const ImU32 topColor = ImGui::GetColorU32(resizeTop
            ? ImGuiCol_ResizeGripActive
            : hoverTop ? ImGuiCol_ResizeGripHovered : ImGuiCol_ResizeGrip);
        const ImU32 leftColor = ImGui::GetColorU32(resizeLeft
            ? ImGuiCol_ResizeGripActive
            : hoverLeft ? ImGuiCol_ResizeGripHovered : ImGuiCol_ResizeGrip);
        const ImU32 rightColor = ImGui::GetColorU32(resizeRight
            ? ImGuiCol_ResizeGripActive
            : hoverRight ? ImGuiCol_ResizeGripHovered : ImGuiCol_ResizeGrip);
        const ImU32 bottomColor = ImGui::GetColorU32(resizeBottom
            ? ImGuiCol_ResizeGripActive
            : hoverBottom ? ImGuiCol_ResizeGripHovered : ImGuiCol_ResizeGrip);
        ImGui::GetForegroundDrawList()->AddRectFilled(
            ImVec2(windowPosition.x + 1.0f, windowPosition.y + 1.0f),
            ImVec2(windowPosition.x + resizeState.size.x - 1.0f, windowPosition.y + 2.0f),
            topColor);
        ImGui::GetForegroundDrawList()->AddRectFilled(
            ImVec2(windowPosition.x + 1.0f, windowPosition.y + 1.0f),
            ImVec2(windowPosition.x + 2.0f, windowPosition.y + resizeState.size.y - 1.0f),
            leftColor);
        ImGui::GetForegroundDrawList()->AddRectFilled(
            ImVec2(windowPosition.x + resizeState.size.x - 2.0f, windowPosition.y + 1.0f),
            ImVec2(windowPosition.x + resizeState.size.x - 1.0f,
                   windowPosition.y + resizeState.size.y - 1.0f),
            rightColor);
        ImGui::GetForegroundDrawList()->AddRectFilled(
            ImVec2(windowPosition.x + 1.0f, windowPosition.y + resizeState.size.y - 2.0f),
            ImVec2(windowPosition.x + resizeState.size.x - 1.0f,
                   windowPosition.y + resizeState.size.y - 1.0f),
            bottomColor);
        ImGui::SetCursorScreenPos(savedCursor);
        ImGui::PopID();
        return true;
    }

    bool DrawChartContextMenu(
        const char* popupId,
        bool open,
        bool& fitContent,
        bool& autoFitX,
        bool& autoFitY,
        const char* copyLabel,
        bool canCopy)
    {
        if (open)
            ImGui::OpenPopup(popupId);

        bool copyRequested = false;
        if (ImGui::BeginPopup(popupId))
        {
            ImPlotPlot* plot = ImPlot::GetCurrentPlot();
            ImPlot::ShowPlotContextMenu(*plot);
            autoFitX = (plot->XAxis(0).Flags & ImPlotAxisFlags_AutoFit) != 0;
            autoFitY = (plot->YAxis(0).Flags & ImPlotAxisFlags_AutoFit) != 0;
            ImGui::Separator();
            ImGui::Checkbox("Fit size to content", &fitContent);

            bool fitBothAxes = autoFitX && autoFitY;
            if (ImGui::Checkbox("Auto fit both axis", &fitBothAxes))
            {
                autoFitX = fitBothAxes;
                autoFitY = fitBothAxes;
                if (fitBothAxes)
                {
                    plot->XAxis(0).Flags |= ImPlotAxisFlags_AutoFit;
                    plot->YAxis(0).Flags |= ImPlotAxisFlags_AutoFit;
                }
                else
                {
                    plot->XAxis(0).Flags &= ~ImPlotAxisFlags_AutoFit;
                    plot->YAxis(0).Flags &= ~ImPlotAxisFlags_AutoFit;
                }
            }

            autoFitX = (plot->XAxis(0).Flags & ImPlotAxisFlags_AutoFit) != 0;
            autoFitY = (plot->YAxis(0).Flags & ImPlotAxisFlags_AutoFit) != 0;
            ImGui::Separator();
            if (canCopy && ImGui::MenuItem(copyLabel))
                copyRequested = true;
            ImGui::EndPopup();
        }
        return copyRequested;
    }

    bool IsChartContextClick()
    {
        return ImGui::IsMouseClicked(ImGuiMouseButton_Right)
            && (ImPlot::IsPlotHovered()
                || ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows));
    }

    class CtrlWheelZoomGuard
    {
    public:
        CtrlWheelZoomGuard()
            : inputMap_(ImPlot::GetInputMap()), originalZoomMod_(inputMap_.ZoomMod)
        {
            const ImGuiIO& io = ImGui::GetIO();
            if (io.KeyCtrl && io.MouseWheel != 0.0f)
            {
                inputMap_.ZoomMod =
                    ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiMod_Alt | ImGuiMod_Super;
                active_ = true;
            }
        }

        ~CtrlWheelZoomGuard()
        {
            Restore();
        }

        void Restore()
        {
            if (active_)
            {
                inputMap_.ZoomMod = originalZoomMod_;
                active_ = false;
            }
        }

    private:
        ImPlotInputMap& inputMap_;
        int originalZoomMod_;
        bool active_ = false;
    };

    bool BeginCtrlScrollableTooltip(
        const char* windowId,
        const char* childId,
        float contentHeight,
        const ImVec2* fixedPosition)
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float width = std::max(240.0f, std::min(480.0f, viewport->WorkSize.x * 0.75f));
        const float maxHeight = std::max(120.0f, std::min(360.0f, viewport->WorkSize.y * 0.55f));
        const float height = std::min(contentHeight, maxHeight);
        if (fixedPosition != nullptr)
            ImGui::SetNextWindowPos(*fixedPosition, ImGuiCond_Always);
        const ImGuiWindowFlags tooltipFlags =
            ImGuiWindowFlags_Tooltip
            | ImGuiWindowFlags_NoTitleBar
            | ImGuiWindowFlags_NoMove
            | ImGuiWindowFlags_NoResize
            | ImGuiWindowFlags_NoSavedSettings
            | ImGuiWindowFlags_NoFocusOnAppearing
            | ImGuiWindowFlags_NoNav
            | ImGuiWindowFlags_AlwaysAutoResize;
        ImGui::Begin(windowId, nullptr, tooltipFlags);
        ImGui::TextDisabled("Maintenez CTRL et utilisez la molette pour faire défiler.");
        const bool childVisible = ImGui::BeginChild(
            childId, ImVec2(width, height), ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollWithMouse);
        const ImGuiIO& io = ImGui::GetIO();
        if (io.KeyCtrl && io.MouseWheel != 0.0f)
            ImGui::SetScrollY(
                ImGui::GetScrollY() - io.MouseWheel * ImGui::GetTextLineHeightWithSpacing() * 3.0f);
        return childVisible;
    }

    void EndCtrlScrollableTooltip(ImVec2& position, ImVec2& size)
    {
        ImGui::EndChild();
        position = ImGui::GetWindowPos();
        size = ImGui::GetWindowSize();
        ImGui::End();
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
            && left.incomeSchedules == right.incomeSchedules
            && left.additionSchedules == right.additionSchedules;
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

    std::vector<std::size_t> GetVisibleChartIndices(
        const std::vector<std::size_t>& visibleSimulationIndices,
        const SimulationReferences& chartSimulations,
        const std::vector<std::size_t>& chartGroupOffsets,
        const std::array<bool, 3>& showAdditionComparisons)
    {
        std::vector<std::size_t> indices;
        indices.reserve(chartSimulations.size());
        for (std::size_t simulationIndex : visibleSimulationIndices)
        {
            const std::size_t firstChartIndex = chartGroupOffsets[simulationIndex];
            const std::size_t endChartIndex = chartGroupOffsets[simulationIndex + 1];
            indices.push_back(firstChartIndex);
            for (std::size_t chartIndex = firstChartIndex + 1;
                 chartIndex < endChartIndex;
                 ++chartIndex)
            {
                const int scenario = chartSimulations[chartIndex]->additionComparisonScenario;
                if (scenario >= 0
                    && static_cast<std::size_t>(scenario) < showAdditionComparisons.size()
                    && showAdditionComparisons[static_cast<std::size_t>(scenario)])
                    indices.push_back(chartIndex);
            }
        }
        return indices;
    }

    std::size_t DrawStatisticsTable(
        const std::vector<InvestSimulationResult>& simulations,
        const std::vector<std::size_t>& visibleIndices,
        std::vector<bool>& hiddenSimulations,
        bool& fitContent)
    {
        static bool sizeColumnsToFitRequested = false;
        static bool resetColumnOrderRequested = false;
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

        if (ImGuiTable* table = ImGui::GetCurrentTable())
        {
            if (sizeColumnsToFitRequested)
            {
                ImGui::TableSetColumnWidthAutoAll(table);
                sizeColumnsToFitRequested = false;
            }
            if (resetColumnOrderRequested)
            {
                for (int column = 0; column < ImGui::TableGetColumnCount(); ++column)
                    ImGui::TableSetColumnDisplayOrder(table, column, column);
                resetColumnOrderRequested = false;
            }
        }

        auto DrawResetMenu = [&]
        {
            if (ImGui::BeginMenu("Reset"))
            {
                if (ImGui::MenuItem("Reset order"))
                    resetColumnOrderRequested = true;
                ImGui::EndMenu();
            }
        };
        auto DrawTableSizingMenuItems = [&]
        {
            if (ImGui::MenuItem("Size all columns to fit"))
                sizeColumnsToFitRequested = true;
            DrawResetMenu();
        };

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
        bool rowContextOpen = false;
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
            if (ImGui::BeginPopupContextItem("##statistics-row-context"))
            {
                rowContextOpen = true;
                ImGui::Checkbox("Fit size to content", &fitContent);
                ImGui::Separator();
                DrawTableSizingMenuItems();
                ImGui::Separator();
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

        if (!rowContextOpen && ImGui::BeginPopupContextWindow(
                "##statistics-context", ImGuiPopupFlags_MouseButtonRight))
        {
            ImGui::Checkbox("Fit size to content", &fitContent);
            ImGui::Separator();
            DrawTableSizingMenuItems();
            ImGui::Separator();
            if (ImGui::MenuItem("Copier toutes les statistiques"))
            {
                const std::string text = BuildAllStatisticsClipboardText(simulations);
                ImGui::SetClipboardText(text.c_str());
            }
            if (ImGui::MenuItem("Cacher toutes les simulations"))
                std::fill(hiddenSimulations.begin(), hiddenSimulations.end(), true);
            if (ImGui::MenuItem("Réafficher toutes les simulations"))
                std::fill(hiddenSimulations.begin(), hiddenSimulations.end(), false);
            ImGui::EndPopup();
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
        const SimulationReferences& simulations,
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
        bool invertX,
        bool invertY,
        bool resetView,
        float plotHeight,
        bool& fitContent,
        bool& autoFitX,
        bool& autoFitY)
    {
        const ImPlotFlags plotFlags =
            (equalAxes ? ImPlotFlags_Equal : ImPlotFlags_None) | ImPlotFlags_NoMenus;
        const ImVec2 initialSize(ImGui::GetContentRegionAvail().x, plotHeight);
        if (!BeginResizableChart(
                "##investment-timeseries-plot-container", initialSize, fitContent))
        {
            ImGui::EndChild();
            return false;
        }
        const ImVec2 requestedPlotSize = ImGui::GetContentRegionAvail();
        CtrlWheelZoomGuard ctrlWheelZoomGuard;
        if (!ImPlot::BeginPlot(
                "Évolution du capital##investment-timeline", requestedPlotSize, plotFlags))
        {
            ImGui::EndChild();
            return false;
        }

        ImPlotAxisFlags xAxisFlags =
            autoFitX ? ImPlotAxisFlags_AutoFit : ImPlotAxisFlags_None;
        ImPlotAxisFlags yAxisFlags =
            autoFitY ? ImPlotAxisFlags_AutoFit : ImPlotAxisFlags_None;
        if (invertX)
            xAxisFlags |= ImPlotAxisFlags_Invert;
        if (invertY)
            yAxisFlags |= ImPlotAxisFlags_Invert;
        ImPlot::SetupAxes(
            "Temps écoulé (années)", "Montant (€)", xAxisFlags, yAxisFlags);
        ImPlot::SetupAxisScale(ImAxis_X1, logX ? ImPlotScale_Log10 : ImPlotScale_Linear);
        ImPlot::SetupAxisScale(ImAxis_Y1, logY ? ImPlotScale_Log10 : ImPlotScale_Linear);
        ImPlot::SetupLegend(ImPlotLocation_NorthEast);

        if (resetView)
        {
            double maxElapsedYears = 0.0;
            double maxAmount = 0.0;
            for (std::size_t index : visibleIndices)
            {
                const auto& simulation = *simulations[index];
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
        bool copyRequested = false;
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
            const auto& simulation = *simulations[visibleIndices[run]];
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
            if (showCapitalWithoutAdditions && !simulation.isAdditionComparison)
                PlotSeries("Capital sans ajouts personnels",
                           &InvestDataPoint::totalCapitalWithoutAdditionalContributions, 3);
            if (showContributionsWithoutAdditions && !simulation.isAdditionComparison)
                PlotSeries("Apports cumulés sans ajouts personnels",
                           &InvestDataPoint::totalContributionsWithoutAdditionalContributions, 4);
            if (showInterestWithoutAdditions && !simulation.isAdditionComparison)
                PlotSeries("Intérêts sans ajouts personnels",
                           &InvestDataPoint::accumulatedInterestWithoutAdditionalContributions, 5);
            if (showEventFlows)
                PlotSeries("Intérêts versés à l'événement avec ajouts",
                           &InvestDataPoint::incomeAtEvent, 6);
            if (showContributionFlows)
                PlotSeries("Apports personnels à l'événement",
                           &InvestDataPoint::contributionAtEvent, 7);
            if (showIncomeWithoutAdditions && !simulation.isAdditionComparison)
                PlotSeries("Intérêts par événement sans ajouts personnels",
                           &InvestDataPoint::incomeWithoutAdditionalContributionsAtEvent, 8);
        }

        if (hoveredMarker < 0 && showAllAtCursor && plotHovered && hoveredCurves.empty())
        {
            for (std::size_t run = 0; run < visibleIndices.size(); ++run)
            {
                const auto& simulation = *simulations[visibleIndices[run]];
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

        const bool chartContextRequested = IsChartContextClick();
        static double curveCopyTargetTimeSeconds = 0.0;
        static std::string curveCopyMarkerName;
        static bool curveCopyTargetsMarker = false;
        if (chartContextRequested)
        {
            curveCopyTargetsMarker = hoveredMarker >= 0;
            curveCopyMarkerName = curveCopyTargetsMarker
                ? markers[static_cast<std::size_t>(hoveredMarker)].name
                : std::string{};
            curveCopyTargetTimeSeconds = curveCopyTargetsMarker
                ? markers[static_cast<std::size_t>(hoveredMarker)].timeSeconds
                : cursorPlotPosition.x * SecondsPerYear;
        }
        const std::string curveCopyLabel = curveCopyTargetsMarker
            ? "Copier les données du marqueur '" + curveCopyMarkerName + "'"
            : "Copier les paramètres et les valeurs au temps ciblé";
        copyRequested = DrawChartContextMenu(
            "##timeseries-chart-context", chartContextRequested, fitContent,
            autoFitX, autoFitY, curveCopyLabel.c_str(),
            true);
        ImPlot::EndPlot();
        ctrlWheelZoomGuard.Restore();
        ImGui::EndChild();
        static std::vector<CurveHoverInfo> cachedCurves;
        static ImVec2 tooltipPosition{};
        static ImVec2 tooltipSize{};
        const bool mouseOverTooltip = tooltipSize.x > 0.0f
            && ImGui::IsMouseHoveringRect(
                tooltipPosition,
                ImVec2(tooltipPosition.x + tooltipSize.x,
                       tooltipPosition.y + tooltipSize.y),
                false);
        if (!hoveredCurves.empty() && !mouseOverTooltip)
            cachedCurves = hoveredCurves;
        if (!cachedCurves.empty() && (!hoveredCurves.empty() || mouseOverTooltip))
        {
            const float rowHeight = ImGui::GetTextLineHeightWithSpacing() * 3.0f
                + ImGui::GetStyle().ItemSpacing.y + 4.0f;
            if (BeginCtrlScrollableTooltip(
                    "##curve-hover-tooltip", "##curve-tooltip-scroll",
                    rowHeight * static_cast<float>(cachedCurves.size()),
                    mouseOverTooltip ? &tooltipPosition : nullptr))
            {
                for (std::size_t i = 0; i < cachedCurves.size(); ++i)
                {
                    const CurveHoverInfo& curve = cachedCurves[i];
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::ColorButton("##hovered-curve-color", curve.color,
                                       ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                                       ImVec2(12, 12));
                    ImGui::SameLine();
                    ImGui::TextUnformatted(curve.label.c_str());
                    ImGui::Text("Temps : %.10g années", curve.elapsedYears);
                    ImGui::Text("Valeur : %s €", FormatMoney(curve.value).c_str());
                    if (i + 1 < cachedCurves.size())
                        ImGui::Separator();
                    ImGui::PopID();
                }
            }
            EndCtrlScrollableTooltip(tooltipPosition, tooltipSize);
        }
        else
            tooltipSize = ImVec2(0.0f, 0.0f);
        if (copyRequested)
        {
            const std::string text = BuildCurveClipboardText(
                simulations, visibleIndices, curveCopyTargetTimeSeconds);
            ImGui::SetClipboardText(text.c_str());
        }
        return true;
    }

    bool DrawComparisonBars(
        const SimulationReferences& simulations,
        const std::vector<std::size_t>& visibleIndices,
        bool showFinalCapital,
        bool showContributions,
        bool showInterest,
        bool showIncomeStatistics,
        bool showReturnStatistics,
        bool logY,
        bool invertX,
        bool invertY,
        bool resetView,
        float plotHeight,
        bool& fitContent,
        bool& autoFitX,
        bool& autoFitY)
    {
        if (visibleIndices.empty())
            return false;

        constexpr std::array<const char*, 20> categoryNames = {
            "Capital final avec ajouts",
            "Capital final sans ajouts",
            "Apports totaux avec ajouts",
            "Capital initial sans ajouts",
            "Ajouts personnels",
            "Intérêts avec ajouts",
            "Intérêts sans ajouts",
            "Rendement sur apports (%)",
            "Rendement annualisé (%)",
            "Nombre de versements d'intérêts",
            "Revenu moyen",
            "Revenu minimum",
            "Revenu maximum",
            "Écart-type des revenus",
            "Dernier revenu",
            "Nombre de versements d'ajouts",
            "Ajout moyen",
            "Ajout maximum",
            "Taux annuel (%)",
            "Durée (années)"
        };
        constexpr std::array<const char*, 20> categoryUnits = {
            "€", "€", "€", "€", "€", "€", "€", "%",
            "%", "versements", "€", "€", "€", "€", "€",
            "versements", "€", "€", "%", "années"
        };
        const std::array<bool, 20> showCategories = {
            showFinalCapital, showFinalCapital,
            showContributions, showContributions, showContributions,
            showInterest, showInterest,
            showReturnStatistics, showReturnStatistics,
            showIncomeStatistics, showIncomeStatistics,
            showIncomeStatistics, showIncomeStatistics,
            showIncomeStatistics, showIncomeStatistics,
            showContributions, showContributions, showContributions,
            showReturnStatistics, showReturnStatistics
        };
        auto IsCategoryVisible = [&](const InvestSimulationResult& simulation,
                                     std::size_t category)
        {
            return showCategories[category]
                && !(simulation.isAdditionComparison
                    && (category == 1 || category == 3 || category == 6))
                && (category != 8 || simulation.hasAnnualizedReturn);
        };
        std::array<double, 20> categoryPositions{};
        for (std::size_t category = 0; category < categoryPositions.size(); ++category)
            categoryPositions[category] = static_cast<double>(category);

        const double barWidth = 0.8 / static_cast<double>(visibleIndices.size());
        std::vector<std::vector<double>> positions(visibleIndices.size());
        std::vector<std::vector<double>> values(visibleIndices.size());
        for (std::size_t simulationIndex = 0; simulationIndex < visibleIndices.size(); ++simulationIndex)
        {
            const auto& simulation = *simulations[visibleIndices[simulationIndex]];
            const std::array<double, 20> simulationValues = {
                simulation.finalCapital,
                simulation.finalCapitalWithoutAdditionalContributions,
                simulation.totalContributions,
                simulation.initialCapital,
                simulation.totalAdditionalContributions,
                simulation.totalInterest,
                simulation.totalInterestWithoutAdditionalContributions,
                simulation.returnOnContributionsPercent,
                simulation.annualizedReturnPercent,
                static_cast<double>(simulation.incomePaymentCount),
                simulation.averageIncome,
                simulation.minimumIncome,
                simulation.maximumIncome,
                simulation.incomeStandardDeviation,
                simulation.lastIncome,
                static_cast<double>(simulation.contributionPaymentCount),
                simulation.averageContribution,
                simulation.maximumContribution,
                simulation.annualRatePercent,
                simulation.durationSeconds / SecondsPerYear
            };
            const double simulationOffset =
                (static_cast<double>(simulationIndex) - (visibleIndices.size() - 1) * 0.5) * barWidth;
            for (std::size_t category = 0; category < simulationValues.size(); ++category)
            {
                if (!IsCategoryVisible(simulation, category))
                    continue;
                positions[simulationIndex].push_back(categoryPositions[category] + simulationOffset);
                values[simulationIndex].push_back(simulationValues[category]);
            }
        }

        const ImVec2 initialSize(ImGui::GetContentRegionAvail().x, plotHeight);
        if (!BeginResizableChart(
                "##investment-bars-plot-container", initialSize, fitContent))
        {
            ImGui::EndChild();
            return false;
        }
        const ImVec2 plotSize = ImGui::GetContentRegionAvail();
        CtrlWheelZoomGuard ctrlWheelZoomGuard;
        if (!ImPlot::BeginPlot(
                "Comparaison des résultats##investment-bars", plotSize, ImPlotFlags_NoMenus))
        {
            ImGui::EndChild();
            return false;
        }

        ImPlotAxisFlags xAxisFlags =
            autoFitX ? ImPlotAxisFlags_AutoFit : ImPlotAxisFlags_None;
        ImPlotAxisFlags yAxisFlags =
            autoFitY ? ImPlotAxisFlags_AutoFit : ImPlotAxisFlags_None;
        if (invertX)
            xAxisFlags |= ImPlotAxisFlags_Invert;
        if (invertY)
            yAxisFlags |= ImPlotAxisFlags_Invert;
        ImPlot::SetupAxes(
            "Statistique", "Valeur (unité selon statistique)", xAxisFlags, yAxisFlags);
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
            ImPlot::SetupAxesLimits(
                -0.5, static_cast<double>(categoryPositions.size()) - 0.5,
                0.0, yMaximum, ImPlotCond_Always);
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
            const auto& simulation = *simulations[visibleIndices[simulationIndex]];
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
                if (!IsCategoryVisible(simulation, category))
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

        const bool chartContextRequested = IsChartContextClick();
        static std::size_t barCopySimulationIndex = std::numeric_limits<std::size_t>::max();
        if (chartContextRequested)
        {
            barCopySimulationIndex = std::numeric_limits<std::size_t>::max();
            if (hoveredBar.simulation != nullptr)
            {
                for (std::size_t index : visibleIndices)
                {
                    if (simulations[index] == hoveredBar.simulation)
                    {
                        barCopySimulationIndex = index;
                        break;
                    }
                }
            }
        }
        const bool copyRequested = DrawChartContextMenu(
            "##bars-chart-context", chartContextRequested, fitContent,
            autoFitX, autoFitY, "Copier les paramètres et les statistiques", true);
        ImPlot::EndPlot();
        ctrlWheelZoomGuard.Restore();
        ImGui::EndChild();
        static std::string cachedBarTitle;
        static std::string cachedBarDetails;
        static ImVec4 cachedBarColor{};
        static ImVec2 barTooltipPosition{};
        static ImVec2 barTooltipSize{};
        const bool mouseOverBarTooltip = barTooltipSize.x > 0.0f
            && ImGui::IsMouseHoveringRect(
                barTooltipPosition,
                ImVec2(barTooltipPosition.x + barTooltipSize.x,
                       barTooltipPosition.y + barTooltipSize.y),
                false);
        if (hoveredBar.simulation != nullptr && !mouseOverBarTooltip)
        {
            const InvestSimulationResult& simulation = *hoveredBar.simulation;
            const bool withoutAdditions = hoveredBar.category == 1
                || hoveredBar.category == 3 || hoveredBar.category == 6;
            cachedBarColor = hoveredBar.color;
            cachedBarTitle = simulation.name + " - " + categoryNames[hoveredBar.category];
            const std::string valueText = std::string(FormatNumberToTextString(
                hoveredBar.value, 8)) + " " + categoryUnits[hoveredBar.category];
            std::ostringstream details;
            details << "Valeur représentée : " << valueText << "\n"
                    << "Capital initial : " << FormatMoney(simulation.initialCapital) << " €\n"
                    << "Taux annuel : " << FormatNumberToTextString(simulation.annualRatePercent, 4) << " %\n"
                    << "Durée : " << FormatNumberToTextString(
                        simulation.durationSeconds / SecondsPerYear, 6) << " années\n"
                    << "Flat tax : " << (simulation.flatTax ? "Oui" : "Non") << "\n"
                    << "Capital final avec ajouts : " << FormatMoney(simulation.finalCapital) << " €\n"
                    << "Capital final sans ajouts : "
                    << FormatMoney(simulation.finalCapitalWithoutAdditionalContributions) << " €\n"
                    << "Apports totaux avec ajouts : " << FormatMoney(simulation.totalContributions) << " €\n"
                    << "Apports totaux sans ajouts : " << FormatMoney(simulation.initialCapital) << " €\n"
                    << "Apports personnels : " << FormatMoney(simulation.totalAdditionalContributions) << " €\n"
                    << "Intérêts avec ajouts : " << FormatMoney(simulation.totalInterest) << " €\n"
                    << "Intérêts sans ajouts : "
                    << FormatMoney(simulation.totalInterestWithoutAdditionalContributions) << " €\n"
                    << "Revenu moyen avec ajouts : " << FormatMoney(simulation.averageIncome) << " €\n"
                    << "Revenu moyen sans ajouts : "
                    << FormatMoney(simulation.averageIncomeWithoutAdditionalContributions) << " €\n"
                    << "Revenu maximum avec/sans ajouts : "
                    << FormatMoney(simulation.maximumIncome) << " € / "
                    << FormatMoney(simulation.maximumIncomeWithoutAdditionalContributions) << " €\n"
                    << "Revenu minimum avec/sans ajouts : "
                    << FormatMoney(simulation.minimumIncome) << " € / "
                    << FormatMoney(simulation.minimumIncomeWithoutAdditionalContributions) << " €\n"
                    << "Versements d'intérêts : "
                    << static_cast<unsigned long long>(simulation.incomePaymentCount) << "\n"
                    << (withoutAdditions
                        ? "Scénario sans versements personnels supplémentaires."
                        : "Scénario avec les versements personnels configurés.");
            cachedBarDetails = details.str();
        }
        if ((!cachedBarTitle.empty() && hoveredBar.simulation != nullptr) || mouseOverBarTooltip)
        {
            if (BeginCtrlScrollableTooltip(
                    "##bar-hover-tooltip", "##bar-tooltip-scroll", 300.0f,
                    mouseOverBarTooltip ? &barTooltipPosition : nullptr))
            {
                ImGui::ColorButton("##hovered-bar-color", cachedBarColor,
                                   ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                                   ImVec2(12, 12));
                ImGui::SameLine();
                ImGui::TextUnformatted(cachedBarTitle.c_str());
                ImGui::Separator();
                ImGui::TextUnformatted(cachedBarDetails.c_str());
            }
            EndCtrlScrollableTooltip(barTooltipPosition, barTooltipSize);
        }
        else
            barTooltipSize = ImVec2(0.0f, 0.0f);
        if (copyRequested)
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
            if (barCopySimulationIndex < simulations.size())
                AppendBarDetails(*simulations[barCopySimulationIndex]);
            else
            {
                for (std::size_t index : visibleIndices)
                    AppendBarDetails(*simulations[index]);
            }
            const std::string text = output.str();
            ImGui::SetClipboardText(text.c_str());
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
        bool resetView,
        bool& fitContent,
        bool& autoFitX,
        bool& autoFitY,
        bool invertX,
        bool invertY)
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
        const std::string chartId = std::string("##pie-resize-") + plotTitle;
        if (!BeginResizableChart(chartId.c_str(), plotSize, fitContent))
        {
            ImGui::EndChild();
            return false;
        }
        const ImVec2 actualPlotSize = ImGui::GetContentRegionAvail();
        CtrlWheelZoomGuard ctrlWheelZoomGuard;
        if (ImPlot::BeginPlot(
                plotTitle, actualPlotSize, ImPlotFlags_Equal | ImPlotFlags_NoMenus))
        {
            ImPlotAxisFlags xAxisFlags = ImPlotAxisFlags_NoDecorations
                | (autoFitX ? ImPlotAxisFlags_AutoFit : ImPlotAxisFlags_None);
            ImPlotAxisFlags yAxisFlags = ImPlotAxisFlags_NoDecorations
                | (autoFitY ? ImPlotAxisFlags_AutoFit : ImPlotAxisFlags_None);
            if (invertX)
                xAxisFlags |= ImPlotAxisFlags_Invert;
            if (invertY)
                yAxisFlags |= ImPlotAxisFlags_Invert;
            ImPlot::SetupAxes(nullptr, nullptr, xAxisFlags, yAxisFlags);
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
            const bool chartContextRequested = IsChartContextClick();
            const bool copyRequested = DrawChartContextMenu(
                withoutAdditions
                    ? "##pie-without-chart-context"
                    : "##pie-with-chart-context",
                chartContextRequested, fitContent, autoFitX, autoFitY,
                "Copier les paramètres et les valeurs", true);
            ImPlot::EndPlot();
            ctrlWheelZoomGuard.Restore();
            ImGui::EndChild();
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
            return true;
        }
        ImGui::EndChild();
        return false;
    }

    void DrawPieChart(
        const SimulationReferences& simulations,
        const std::vector<std::size_t>& visibleIndices,
        const std::vector<std::size_t>& chartGroupOffsets,
        const std::vector<std::vector<std::array<InvestSimulationResult, 3>>>& allIndividualAdditionComparisons,
        const std::array<bool, 3>& showAdditionComparisons,
        int& selectedSimulation,
        int& selectedAddition,
        bool showInitialCapital,
        bool showAdditionalContributions,
        bool showInterestFromInitialCapital,
        bool showInterestFromAdditions,
        bool invertX,
        bool invertY,
        bool& resetWithAdditions,
        bool& resetWithoutAdditions,
        float& withAdditionsHeight,
        float& withoutAdditionsHeight,
        bool& fitContent,
        bool& withAutoFitX,
        bool& withAutoFitY,
        bool& withoutAutoFitX,
        bool& withoutAutoFitY)
    {
        if (visibleIndices.empty())
            return;

        selectedSimulation = std::clamp(
            selectedSimulation, 0, static_cast<int>(visibleIndices.size()) - 1);
        const std::size_t baseIndex =
            visibleIndices[static_cast<std::size_t>(selectedSimulation)];
        const std::size_t firstChartIndex = chartGroupOffsets[baseIndex];
        const auto& individualAdditionComparisons = allIndividualAdditionComparisons[baseIndex];
        const InvestSimulationResult& simulation = *simulations[firstChartIndex];
        if (ImGui::BeginCombo("Simulation##pie-source", simulation.name.c_str()))
        {
            for (std::size_t i = 0; i < visibleIndices.size(); ++i)
            {
                const bool selected = static_cast<int>(i) == selectedSimulation;
                ImGui::PushID(static_cast<int>(visibleIndices[i]));
                const InvestSimulationResult& candidate =
                    *simulations[chartGroupOffsets[visibleIndices[i]]];
                if (ImGui::Selectable(candidate.name.c_str(), selected))
                    selectedSimulation = static_cast<int>(i);
                if (selected)
                    ImGui::SetItemDefaultFocus();
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        const InvestSimulationResult& selectedSimulationData = *simulations[firstChartIndex];
        selectedAddition = std::clamp(
            selectedAddition, 0,
            std::max(0, static_cast<int>(individualAdditionComparisons.size()) - 1));
        if (!individualAdditionComparisons.empty())
        {
            const auto& selectedAdditionScenarios =
                individualAdditionComparisons[static_cast<std::size_t>(selectedAddition)];
            const int additionNumber = selectedAdditionScenarios[0].comparedAdditionIndex + 1;
            const std::string currentAdditionLabel =
                "Ajout " + std::to_string(additionNumber);
            if (ImGui::BeginCombo(
                    "Comparer un ajout spécifique##pie-addition-source",
                    currentAdditionLabel.c_str()))
            {
                for (std::size_t i = 0; i < individualAdditionComparisons.size(); ++i)
                {
                    const int candidateNumber =
                        individualAdditionComparisons[i][0].comparedAdditionIndex + 1;
                    const std::string label = "Ajout " + std::to_string(candidateNumber);
                    const bool selected = static_cast<int>(i) == selectedAddition;
                    if (ImGui::Selectable(label.c_str(), selected))
                        selectedAddition = static_cast<int>(i);
                    if (selected)
                        ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
        }

        static std::array<bool, 3> resetComparisonViews{};
        static std::array<bool, 3> comparisonAutoFitX{};
        static std::array<bool, 3> comparisonAutoFitY{};
        static std::array<bool, 3> resetIndividualComparisonViews{};
        static std::array<bool, 3> individualComparisonAutoFitX{};
        static std::array<bool, 3> individualComparisonAutoFitY{};
        const bool allPieAxesAutoFit =
            withAutoFitX && withAutoFitY
            && withoutAutoFitX && withoutAutoFitY
            && std::all_of(comparisonAutoFitX.begin(), comparisonAutoFitX.end(),
                           [](bool enabled) { return enabled; })
            && std::all_of(comparisonAutoFitY.begin(), comparisonAutoFitY.end(),
                           [](bool enabled) { return enabled; })
            && (individualAdditionComparisons.empty()
                || (std::all_of(individualComparisonAutoFitX.begin(),
                                individualComparisonAutoFitX.end(),
                                [](bool enabled) { return enabled; })
                    && std::all_of(individualComparisonAutoFitY.begin(),
                                   individualComparisonAutoFitY.end(),
                                   [](bool enabled) { return enabled; })));
        bool setAllPieAxesAutoFit = allPieAxesAutoFit;
        if (ImGui::Checkbox(
                "Auto fit both axis on all camembert", &setAllPieAxesAutoFit))
        {
            withAutoFitX = setAllPieAxesAutoFit;
            withAutoFitY = setAllPieAxesAutoFit;
            withoutAutoFitX = setAllPieAxesAutoFit;
            withoutAutoFitY = setAllPieAxesAutoFit;
            comparisonAutoFitX.fill(setAllPieAxesAutoFit);
            comparisonAutoFitY.fill(setAllPieAxesAutoFit);
            individualComparisonAutoFitX.fill(setAllPieAxesAutoFit);
            individualComparisonAutoFitY.fill(setAllPieAxesAutoFit);
        }

        const float plotWidth = std::max(
            1.0f,
            (ImGui::GetContentRegionAvail().x
                - 2.0f * ImGui::GetStyle().ItemSpacing.x) / 3.0f);
        int column = 0;
        auto DrawPieCard = [&](const InvestSimulationResult& data, const char* title,
                               const char* id, bool withoutAdditions,
                               bool& resetView, float height,
                               bool& autoFitX, bool& autoFitY)
        {
            ImGui::BeginGroup();
            ImGui::TextWrapped("%s", title);
            const double finalCapitalTotal = withoutAdditions
                ? data.finalCapitalWithoutAdditionalContributions
                : data.finalCapital;
            ImGui::Text("Capital final total : %s €",
                        FormatMoney(finalCapitalTotal).c_str());
            const std::string resetLabel =
                std::string("Réinitialiser la vue##pie-reset-") + id;
            if (ImGui::SmallButton(resetLabel.c_str()))
                resetView = true;
            const std::string plotTitle = "###investment-pie-" + std::string(id);
            if (DrawPieScenario(
                    data, plotTitle.c_str(), ImVec2(plotWidth, height),
                    withoutAdditions, showInitialCapital,
                    showAdditionalContributions, showInterestFromInitialCapital,
                    showInterestFromAdditions, resetView, fitContent,
                    autoFitX, autoFitY, invertX, invertY))
                resetView = false;
            ImGui::EndGroup();

            ++column;
            if (column < 3)
                ImGui::SameLine();
            else
                column = 0;
        };

        DrawPieCard(
            selectedSimulationData, "Ajouts configurés", "base", false,
            resetWithAdditions, withAdditionsHeight, withAutoFitX, withAutoFitY);
        for (std::size_t i = 0; i < showAdditionComparisons.size(); ++i)
        {
            if (!showAdditionComparisons[i])
                continue;
            DrawPieCard(
                *simulations[firstChartIndex + i + 1],
                AdditionComparisonLabels[i],
                ("comparison-" + std::to_string(i)).c_str(), false,
                resetComparisonViews[i], withAdditionsHeight,
                comparisonAutoFitX[i], comparisonAutoFitY[i]);
        }
        if (!individualAdditionComparisons.empty())
        {
            const auto& selectedAdditionScenarios =
                individualAdditionComparisons[static_cast<std::size_t>(selectedAddition)];
            for (std::size_t i = 0; i < showAdditionComparisons.size(); ++i)
            {
                if (!showAdditionComparisons[i])
                    continue;
                const int additionNumber =
                    selectedAdditionScenarios[i].comparedAdditionIndex + 1;
                const std::string title = "Ajout " + std::to_string(additionNumber)
                    + " — " + AdditionComparisonLabels[i];
                DrawPieCard(
                    selectedAdditionScenarios[i],
                    title.c_str(),
                    ("addition-" + std::to_string(additionNumber)
                        + "-" + std::to_string(i)).c_str(),
                    false, resetIndividualComparisonViews[i],
                    withAdditionsHeight, individualComparisonAutoFitX[i],
                    individualComparisonAutoFitY[i]);
            }
        }
        DrawPieCard(
            selectedSimulationData, "Sans ajouts personnels", "without", true,
            resetWithoutAdditions, withoutAdditionsHeight,
            withoutAutoFitX, withoutAutoFitY);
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
    result.isAdditionComparison = false;
    result.additionComparisonScenario = -1;
    result.comparedAdditionIndex = -1;

    std::array<InvestSimulationResult, 3> comparisons;
    auto ApplyComparisonScenario = [&](InvestAdditionSchedule& schedule, std::size_t scenario)
    {
        if (scenario == 0)
        {
            const double requestedStart = schedule.startAtSimulationStart
                ? 0.0
                : schedule.startDelaySeconds;
            const double requestedEnd = schedule.endAtSimulationEnd
                || requestedStart >= result.durationSeconds
                ? result.durationSeconds
                : requestedStart + std::min(
                    schedule.endDelaySeconds,
                    result.durationSeconds - requestedStart);
            schedule.startAtSimulationStart = true;
            schedule.startDelaySeconds = 0.0;
            if (!schedule.endAtSimulationEnd)
                schedule.endDelaySeconds = requestedEnd;
        }
        else if (scenario == 1)
            schedule.endAtSimulationEnd = true;
        else
        {
            schedule.startAtSimulationStart = true;
            schedule.startDelaySeconds = 0.0;
            schedule.endAtSimulationEnd = true;
        }
    };
    auto BuildComparison = [&](std::vector<InvestAdditionSchedule> schedules,
                               std::size_t scenario, int comparedAdditionIndex)
    {
        InvestSimulationResult comparisonResult;
        const bool hasContributions = std::any_of(
            schedules.begin(), schedules.end(), [](const InvestAdditionSchedule& schedule)
            {
                return schedule.amount > 0.0;
            });
        if (hasContributions)
        {
            Invest calculation(
                result.initialCapital, result.annualRatePercent, result.flatTax,
                schedules, result.incomeSchedules, result.durationSeconds);
            comparisonResult = calculation.Result();
        }
        else
        {
            comparisonResult = result;
            comparisonResult.additionSchedules = schedules;
        }
        comparisonResult.name = result.name + " — ";
        if (comparedAdditionIndex >= 0)
            comparisonResult.name += "Ajout " + std::to_string(comparedAdditionIndex + 1) + " — ";
        comparisonResult.name += AdditionComparisonLabels[scenario];
        comparisonResult.isAdditionComparison = true;
        comparisonResult.additionComparisonScenario = static_cast<int>(scenario);
        comparisonResult.comparedAdditionIndex = comparedAdditionIndex;
        return comparisonResult;
    };

    for (std::size_t scenario = 0; scenario < comparisons.size(); ++scenario)
    {
        std::vector<InvestAdditionSchedule> schedules = result.additionSchedules;
        for (InvestAdditionSchedule& schedule : schedules)
            ApplyComparisonScenario(schedule, scenario);
        comparisons[scenario] = BuildComparison(
            std::move(schedules), scenario, -1);
    }

    std::vector<std::array<InvestSimulationResult, 3>> individualComparisons;
    for (std::size_t additionIndex = 0;
         additionIndex < result.additionSchedules.size();
         ++additionIndex)
    {
        if (result.additionSchedules[additionIndex].amount <= 0.0)
            continue;

        std::array<InvestSimulationResult, 3> additionScenarios;
        for (std::size_t scenario = 0; scenario < additionScenarios.size(); ++scenario)
        {
            std::vector<InvestAdditionSchedule> schedules = result.additionSchedules;
            ApplyComparisonScenario(schedules[additionIndex], scenario);
            additionScenarios[scenario] = BuildComparison(
                std::move(schedules), scenario, static_cast<int>(additionIndex));
        }
        individualComparisons.push_back(std::move(additionScenarios));
    }

    simulations_.push_back(std::move(result));
    additionComparisons_.push_back(std::move(comparisons));
    individualAdditionComparisons_.push_back(std::move(individualComparisons));
    hiddenSimulations_.push_back(false);
}

void InvestDashboard::Draw(bool* open)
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
    static bool timeInvertX = false;
    static bool timeInvertY = false;
    static bool timeAutoFitX = false;
    static bool timeAutoFitY = false;
    static bool equalTimeAxes = false;
    static bool showAllAtCursor = true;
    static bool resetTimeView = false;
    static bool fitStatisticsContent = false;
    static bool fitTimeSeriesContent = false;
    static bool fitBarsContent = false;
    static bool fitPieContent = false;
    static bool statisticsExpanded = false;
    static bool timeSeriesExpanded = true;
    static bool barsExpanded = true;
    static bool pieExpanded = true;
    static bool barsShowFinalCapital = true;
    static bool barsShowContributions = true;
    static bool barsShowInterest = true;
    static bool barsShowIncomeStatistics = true;
    static bool barsShowReturnStatistics = true;
    static bool barsLogY = false;
    static bool barsInvertX = false;
    static bool barsInvertY = false;
    static bool barsAutoFitX = false;
    static bool barsAutoFitY = false;
    static bool resetBarsView = false;
    static bool resetPieWithView = false;
    static bool resetPieWithoutView = false;
    static float pieWithChartHeight = 380.0f;
    static float pieWithoutChartHeight = 380.0f;
    static bool pieWithAutoFitX = false;
    static bool pieWithAutoFitY = false;
    static bool pieWithoutAutoFitX = false;
    static bool pieWithoutAutoFitY = false;
    static bool hideDuplicates = false;
    static std::array<bool, 3> showAdditionComparisons = {true, true, true};
    static std::array<bool, 3> timeAdditionComparisons = {true, true, true};
    static std::array<bool, 3> barsAdditionComparisons = {true, true, true};
    static std::array<bool, 3> pieAdditionComparisons = {true, true, true};
    static bool pieShowInitialCapital = true;
    static bool pieShowAdditionalContributions = true;
    static bool pieShowInterestFromInitialCapital = true;
    static bool pieShowInterestFromAdditions = true;
    static bool pieInvertX = false;
    static bool pieInvertY = false;
    static int selectedPieSimulation = 0;
    static int selectedPieAddition = 0;

    const ImVec2 displaySize = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSizeConstraints(ImVec2(320.0f, 240.0f), displaySize);
    ImGui::SetNextWindowSize(
        ImVec2(
            std::min(1250.0f, std::max(320.0f, displaySize.x * 0.96f)),
            std::min(900.0f, std::max(240.0f, displaySize.y * 0.94f))),
        ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Dashboard de simulation d'investissement", open))
    {
        ImGui::End();
        return;
    }

    if (ImGui::Checkbox(
            "Afficher les temporalités sur une seule ligne", &markerLayoutMaster_))
        markerUnitsOnSameLine_ = markerLayoutMaster_;

    ImGui::Text("Simulations enregistrées : %zu", simulations_.size());
    ImGui::SameLine();
    if (ImGui::Button("Effacer l'historique"))
    {
        simulations_.clear();
        additionComparisons_.clear();
        individualAdditionComparisons_.clear();
        hiddenSimulations_.clear();
        selectedPieSimulation = 0;
        selectedPieAddition = 0;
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
    ImGui::TextDisabled(
        "Redimensionnez les panneaux par leur bord et les graphiques par leurs quatre bords.");
    ImGui::TextUnformatted("Comparaison générale des calendriers d'ajouts :");
    bool masterComparisonChanged = false;
    for (std::size_t i = 0; i < showAdditionComparisons.size(); ++i)
    {
        if (i > 0)
            ImGui::SameLine();
        if (ImGui::Checkbox(
                AdditionComparisonFilterLabels[i], &showAdditionComparisons[i]))
            masterComparisonChanged = true;
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", AdditionComparisonLabels[i]);
    }
    if (masterComparisonChanged)
    {
        timeAdditionComparisons = showAdditionComparisons;
        barsAdditionComparisons = showAdditionComparisons;
        pieAdditionComparisons = showAdditionComparisons;
    }

    if (BeginResizableSection(
            "##investment-statistics-panel", 300.0f, fitStatisticsContent,
            statisticsExpanded))
    {
        if (DrawSectionHeader("Statistiques détaillées par simulation", statisticsExpanded))
        {
            const std::size_t indexToDelete =
                DrawStatisticsTable(
                    simulations_, historyIndices, hiddenSimulations_, fitStatisticsContent);
            if (indexToDelete < simulations_.size())
            {
                additionComparisons_.erase(
                    additionComparisons_.begin()
                    + static_cast<std::ptrdiff_t>(indexToDelete));
                individualAdditionComparisons_.erase(
                    individualAdditionComparisons_.begin()
                    + static_cast<std::ptrdiff_t>(indexToDelete));
                simulations_.erase(simulations_.begin() + static_cast<std::ptrdiff_t>(indexToDelete));
                hiddenSimulations_.erase(
                    hiddenSimulations_.begin() + static_cast<std::ptrdiff_t>(indexToDelete));
                selectedPieSimulation = 0;
            }
            historyIndices = GetVisibleSimulationIndices(simulations_, hideDuplicates);
            visibleIndices = GetVisibleSimulationIndices(
                simulations_, hideDuplicates, &hiddenSimulations_);
        }
        else
            DrawSectionContextMenu(
                "##statistics-context-collapsed", fitStatisticsContent,
                ImGuiPopupFlags_MouseButtonRight);
    }
    ImGui::EndChild();

    SimulationReferences chartSimulations;
    std::vector<std::size_t> chartGroupOffsets;
    chartSimulations.reserve(simulations_.size() * (GlobalComparisonVariantsPerSimulation + 1));
    chartGroupOffsets.reserve(simulations_.size() + 1);
    for (std::size_t i = 0; i < simulations_.size(); ++i)
    {
        chartGroupOffsets.push_back(chartSimulations.size());
        chartSimulations.push_back(&simulations_[i]);
        for (const InvestSimulationResult& comparison : additionComparisons_[i])
            chartSimulations.push_back(&comparison);
        for (const auto& additionScenarios : individualAdditionComparisons_[i])
        {
            for (const InvestSimulationResult& comparison : additionScenarios)
                chartSimulations.push_back(&comparison);
        }
    }
    chartGroupOffsets.push_back(chartSimulations.size());

    if (BeginResizableSection(
            "##investment-timeseries-panel", 540.0f, fitTimeSeriesContent,
            timeSeriesExpanded))
    {
        DrawSectionContextMenu("##timeseries-context", fitTimeSeriesContent);
        if (DrawSectionHeader("Courbes temporelles", timeSeriesExpanded))
        {
            DrawAdditionComparisonFilters(
                "timeseries-comparisons", timeAdditionComparisons);
            if (ImGui::CollapsingHeader("Options des courbes et des marqueurs"))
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
                ImGui::Checkbox("Inverser l'axe X##time", &timeInvertX);
                ImGui::SameLine();
                ImGui::Checkbox("Inverser l'axe Y##time", &timeInvertY);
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
                ImGui::Separator();
                ImGui::InputText("Nom du marqueur", markerInputName_, sizeof(markerInputName_));
                double maximumMarkerTime = 0.0;
                for (std::size_t index : visibleIndices)
                    maximumMarkerTime = std::max(maximumMarkerTime, simulations_[index].durationSeconds);
                if (ImGui::Checkbox(
                    "Afficher les temporalités sur une seule ligne##marker",
                    &markerUnitsOnSameLine_))
                    markerLayoutMaster_ = markerUnitsOnSameLine_;
                DurationInput::Draw("##marker-duration", markerInputSeconds_, 0.0,
                                    markerUnitsOnSameLine_, std::max(1.0, maximumMarkerTime));
                if (ImGui::Button("Ajouter le marqueur"))
                {
                    std::string markerName = markerInputName_;
                    const auto existingMarker = std::find_if(
                        markers_.begin(), markers_.end(), [&](const InvestDashboardMarker& marker)
                        {
                            const double tolerance = 16.0 * std::numeric_limits<double>::epsilon()
                                * std::max({1.0, std::abs(marker.timeSeconds),
                                           std::abs(markerInputSeconds_)});
                            return std::abs(marker.timeSeconds - markerInputSeconds_) <= tolerance;
                        });
                    if (existingMarker != markers_.end())
                    {
                        if (IsDefaultMarkerName(existingMarker->name) && !markerName.empty())
                        {
                            existingMarker->name = std::move(markerName);
                        }
                        else if (!markerName.empty())
                        {
                            existingMarker->name += ", " + markerName;
                        }
                    }
                    else
                    {
                        if (markerName.empty())
                            markerName = MakeDefaultMarkerName(markers_);
                        markers_.push_back({std::move(markerName), markerInputSeconds_});
                    }

                    markerInputName_[0] = '\0';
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
            }
            ImGui::TextDisabled("Glisser = déplacer; molette = zoomer; double-clic = ajuster. "
                                "Survolez un repère pour lire toutes les séries à cet instant.");
            const std::vector<std::size_t> timeChartVisibleIndices =
                GetVisibleChartIndices(
                    visibleIndices, chartSimulations, chartGroupOffsets,
                    timeAdditionComparisons);
            if (DrawTimeSeries(
                    chartSimulations, timeChartVisibleIndices, markers_,
                showCapital, showContributions, showInterest,
                showCapitalWithoutAdditions, showContributionsWithoutAdditions,
                showInterestWithoutAdditions, showEventFlows, showContributionFlows,
                showIncomeWithoutAdditions, showAllAtCursor, timeLogX, timeLogY, equalTimeAxes,
                timeInvertX, timeInvertY,
                resetTimeView, 380.0f, fitTimeSeriesContent,
                timeAutoFitX, timeAutoFitY))
                resetTimeView = false;
        }
    }
    ImGui::EndChild();

    if (BeginResizableSection(
            "##investment-bars-panel", 430.0f, fitBarsContent, barsExpanded))
    {
        DrawSectionContextMenu("##bars-context", fitBarsContent);
        if (DrawSectionHeader("Comparaison en bâtons", barsExpanded))
        {
            DrawAdditionComparisonFilters(
                "bars-comparisons", barsAdditionComparisons);
            if (ImGui::CollapsingHeader("Statistiques et axes##bars-options"))
            {
                DrawMetricCheckbox(
                    "Capital final avec/sans ajouts", &barsShowFinalCapital);
                DrawMetricCheckbox(
                    "Apports avec/sans ajouts", &barsShowContributions);
                ImGui::NewLine();
                DrawMetricCheckbox(
                    "Intérêts avec/sans ajouts", &barsShowInterest);
                DrawMetricCheckbox(
                    "Statistiques des revenus", &barsShowIncomeStatistics);
                ImGui::NewLine();
                DrawMetricCheckbox(
                    "Rendements et paramètres", &barsShowReturnStatistics);
                ImGui::NewLine();
                ImGui::Checkbox("Axe Y logarithmique##bars", &barsLogY);
                ImGui::SameLine();
                ImGui::Checkbox("Inverser l'axe X##bars", &barsInvertX);
                ImGui::SameLine();
                ImGui::Checkbox("Inverser l'axe Y##bars", &barsInvertY);
                ImGui::SameLine();
                if (ImGui::Button("Réinitialiser la vue des bâtons"))
                {
                    resetBarsView = true;
                    barsLogY = false;
                }
            }
            const std::vector<std::size_t> barsChartVisibleIndices =
                GetVisibleChartIndices(
                    visibleIndices, chartSimulations, chartGroupOffsets,
                    barsAdditionComparisons);
            if (DrawComparisonBars(
                    chartSimulations, barsChartVisibleIndices, barsShowFinalCapital,
                    barsShowContributions, barsShowInterest, barsShowIncomeStatistics,
                    barsShowReturnStatistics, barsLogY, barsInvertX, barsInvertY,
                    resetBarsView,
                    330.0f, fitBarsContent, barsAutoFitX, barsAutoFitY))
                resetBarsView = false;
        }
    }
    ImGui::EndChild();

    if (BeginResizableSection(
            "##investment-pie-panel", 460.0f, fitPieContent, pieExpanded))
    {
        DrawSectionContextMenu("##pie-context", fitPieContent);
        if (DrawSectionHeader("Répartition en camembert", pieExpanded))
        {
            DrawAdditionComparisonFilters(
                "pie-comparisons", pieAdditionComparisons);
            if (ImGui::CollapsingHeader("Secteurs affichés##pie-options"))
            {
                DrawMetricCheckbox("Capital initial##pie", &pieShowInitialCapital);
                DrawMetricCheckbox("Ajouts##pie", &pieShowAdditionalContributions);
                ImGui::NewLine();
                DrawMetricCheckbox("Intérêts sur capital initial##pie", &pieShowInterestFromInitialCapital);
                DrawMetricCheckbox("Intérêts générés par les ajouts##pie", &pieShowInterestFromAdditions);
                ImGui::NewLine();
                ImGui::Checkbox("Inverser l'axe X##pie", &pieInvertX);
                ImGui::SameLine();
                ImGui::Checkbox("Inverser l'axe Y##pie", &pieInvertY);
            }
            DrawPieChart(chartSimulations, visibleIndices, chartGroupOffsets,
                         individualAdditionComparisons_, pieAdditionComparisons,
                         selectedPieSimulation, selectedPieAddition, pieShowInitialCapital,
                         pieShowAdditionalContributions, pieShowInterestFromInitialCapital,
                         pieShowInterestFromAdditions, pieInvertX, pieInvertY,
                         resetPieWithView, resetPieWithoutView,
                         pieWithChartHeight, pieWithoutChartHeight, fitPieContent,
                         pieWithAutoFitX, pieWithAutoFitY,
                         pieWithoutAutoFitX, pieWithoutAutoFitY);
        }
    }
    ImGui::EndChild();

    ImGui::End();
}
