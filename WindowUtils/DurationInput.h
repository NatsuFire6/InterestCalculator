#pragma once

#include "FormatNumber.h"
#include "imguiCustom.h"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace DurationInput
{
    constexpr double SecondsPerMinute = 60.0;
    constexpr double SecondsPerHour = 60.0 * SecondsPerMinute;
    constexpr double SecondsPerDay = 24.0 * SecondsPerHour;
    constexpr double SecondsPerWeek = 7.0 * SecondsPerDay;
    constexpr double SecondsPerMonth = 30.0 * SecondsPerDay;
    constexpr double SecondsPerYear = 365.0 * SecondsPerDay;
    constexpr double MaximumSeconds =
        static_cast<double>(std::numeric_limits<long long>::max() / 2) * SecondsPerYear;

    struct Parts
    {
        double years = 0.0;
        double months = 0.0;
        double weeks = 0.0;
        double days = 0.0;
        double hours = 0.0;
        double minutes = 0.0;
        double seconds = 0.0;
    };

    inline Parts Split(double totalSeconds, double maximumSeconds)
    {
        long double remaining = std::clamp(
            static_cast<long double>(totalSeconds),
            0.0L,
            static_cast<long double>(maximumSeconds));
        Parts parts;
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

    inline double Join(const Parts& parts, double maximumSeconds)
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
            totalSeconds, 0.0L, static_cast<long double>(maximumSeconds)));
    }

    inline void HelpMarker(const char* description)
    {
        ImGui::TextDisabled("(?)");
        if (ImGui::BeginItemTooltip())
        {
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
            ImGui::TextUnformatted(description);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }

    inline void Draw(
        const char* section,
        double& totalSeconds,
        double minimumSeconds,
        bool unitsOnSameLine,
        double maximumSeconds = MaximumSeconds)
    {
        maximumSeconds = std::max(minimumSeconds, maximumSeconds);
        totalSeconds = std::clamp(totalSeconds, minimumSeconds, maximumSeconds);
        Parts parts = Split(totalSeconds, maximumSeconds);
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
                totalSeconds = std::max(minimumSeconds, totalSeconds - step * unitSeconds);
                parts = Split(totalSeconds, maximumSeconds);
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
                totalSeconds = std::min(maximumSeconds, totalSeconds + step * unitSeconds);
                parts = Split(totalSeconds, maximumSeconds);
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
                 maximumSeconds / SecondsPerYear, "année(s)", true);
        DrawUnit("Mois", parts.months, SecondsPerMonth, 12.0, "mois", false);
        DrawUnit("Semaines", parts.weeks, SecondsPerWeek, 4.0, "semaine(s)", false);
        DrawUnit("Jours", parts.days, SecondsPerDay, 7.0, "jour(s)", false);
        DrawUnit("Heures", parts.hours, SecondsPerHour, 24.0, "heure(s)", false);
        DrawUnit("Minutes", parts.minutes, SecondsPerMinute, 60.0, "minute(s)", false);
        DrawUnit("Secondes", parts.seconds, 1.0, 60.0, "seconde(s)", false);

        totalSeconds = std::clamp(Join(parts, maximumSeconds), minimumSeconds, maximumSeconds);
        ImGui::PopID();

        const std::string formatted = FormatDuration(TimeUnit::Seconde, totalSeconds);
        ImGui::Text("Temps converti : %.2f secondes (%s)",
                    totalSeconds, formatted.c_str());
        ImGui::DragDouble("Modifier directement (secondes)", &totalSeconds,
                          1.0f, minimumSeconds, maximumSeconds, "%.2f s");
    }
}
