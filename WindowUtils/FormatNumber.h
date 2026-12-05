//
// Created by LA TOUR MSI DU TURFU on 20/01/2026.
//

#pragma once
#include <string>
#include <type_traits>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <stdexcept>

template<typename T>
std::string FormatNumberToTextString(T value, int precision = 2) {
    static_assert(std::is_arithmetic_v<T>, "T must be a numeric type");
    if (precision < 0) throw std::invalid_argument("Precision cannot be negative");

    std::stringstream ss;
    ss << std::fixed << std::setprecision(precision) << value;
    std::string s = ss.str();

    size_t dotPos = s.find('.');
    if (dotPos == std::string::npos) dotPos = s.size();
    int insertPos = static_cast<int>(dotPos) - 3;
    while (insertPos > 0)
    {
        if (s[insertPos - 1] == '-') break;
        s.insert(insertPos, " ");
        insertPos -= 3;
    }
    return s;
}
template<typename T>
const char* FormatNumberToTextChar(T value, int precision = 2)
{
    static_assert(std::is_arithmetic_v<T>, "T must be a numeric type");
    if (precision < 0) throw std::invalid_argument("Precision cannot be negative");

    thread_local std::string result;
    std::stringstream ss;
    ss << std::fixed << std::setprecision(precision) << value;
    result = ss.str();

    // Recherche de la position de la virgule
    size_t dotPos = result.find('.');
    if (dotPos == std::string::npos) dotPos = result.size();
    // Ajout d'un espace tous les 3 chiffres
    int insertPos = static_cast<int>(dotPos) - 3;
    while (insertPos > 0)
    {
        // Ne pas séparer le signe négatif
        if (result[insertPos - 1] == '-') break;
        result.insert(insertPos, " ");
        insertPos -= 3;
    }
    return result.c_str();
}
enum class TimeUnit {
    Year,
    Month,
    Week,
    Day,
    Hour,
    Minute,
    Seconde
};

template<typename T>
std::string FormatDuration(TimeUnit type, T value)
{
    static_assert(std::is_arithmetic_v<T>, "T must be a numeric type");

    constexpr long double SECOND = 1.0L;
    constexpr long double MINUTE = 60.0L;
    constexpr long double HOUR   = 3600.0L;
    constexpr long double DAY    = 86400.0L;
    constexpr long double WEEK   = 604800.0L;
    constexpr long double MONTH  = 2592000.0L;
    constexpr long double YEAR   = 31536000.0L;
    long double totalSeconds = static_cast<long double>(value);
    switch (type)
    {
        case TimeUnit::Year:    totalSeconds *= YEAR; break;
        case TimeUnit::Month:   totalSeconds *= MONTH; break;
        case TimeUnit::Week:    totalSeconds *= WEEK; break;
        case TimeUnit::Day:     totalSeconds *= DAY; break;
        case TimeUnit::Hour:    totalSeconds *= HOUR; break;
        case TimeUnit::Minute:  totalSeconds *= MINUTE; break;
        case TimeUnit::Seconde: break;
        default:
            throw std::invalid_argument("Invalid time unit");
    }

    const long double nearestSecond = std::round(totalSeconds);
    const long double roundingTolerance =
        2.0L * std::numeric_limits<double>::epsilon()
        * std::max(1.0L, std::abs(totalSeconds));
    if (std::abs(totalSeconds - nearestSecond) <= roundingTolerance)
        totalSeconds = nearestSecond;

    const bool negative = totalSeconds < 0;
    totalSeconds = std::abs(totalSeconds);
    long long years = static_cast<long long>(totalSeconds / YEAR);
    totalSeconds = std::fmod(totalSeconds, YEAR);
    long long months = static_cast<long long>(totalSeconds / MONTH);
    totalSeconds = std::fmod(totalSeconds, MONTH);
    long long weeks = static_cast<long long>(totalSeconds / WEEK);
    totalSeconds = std::fmod(totalSeconds, WEEK);
    long long days = static_cast<long long>(totalSeconds / DAY);
    totalSeconds = std::fmod(totalSeconds, DAY);
    long long hours = static_cast<long long>(totalSeconds / HOUR);
    totalSeconds = std::fmod(totalSeconds, HOUR);
    long long minutes = static_cast<long long>(totalSeconds / MINUTE);
    long double seconds = std::fmod(totalSeconds, MINUTE);

    std::stringstream ss;
    if (negative) ss << "-";
    ss << years   << " annee(s), "
       << months  << " mois, "
       << weeks   << " semaine(s), "
       << days    << " jour(s), "
       << hours   << " heure(s), "
       << minutes << " minute(s), "
       << std::setprecision(10) << std::defaultfloat
       << seconds << " seconde(s)";
    return ss.str();
}

#include <chrono>
#include <string>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <type_traits>
#include <limits>

namespace DurationUtils
{
    using namespace std::chrono;

    // Ajoute un nombre de mois à une date.
    // Si le jour n'existe pas dans le mois cible,
    // utilise le dernier jour de ce mois.
    inline sys_days AddMonths(sys_days date, int months)
    {
        year_month_day ymd{date};

        year_month ym = ymd.year() / ymd.month();
        ym += std::chrono::months{months};

        year_month_day_last lastDay{
            ym.year(),
            month_day_last{ym.month()}
        };

        unsigned day = std::min(
            static_cast<unsigned>(ymd.day()),
            static_cast<unsigned>(lastDay.day())
        );

        return sys_days{ym / std::chrono::day{day}};
    }
}

template<typename T>
std::string FormatDuration(
    TimeUnit type,
    T value,
    std::chrono::year_month_day startDate
)
{
    static_assert(std::is_arithmetic_v<T>,
                  "T must be a numeric type");

    using namespace std::chrono;
    using namespace DurationUtils;

    if (!startDate.ok())
        throw std::invalid_argument("Invalid start date");

    if (!std::isfinite(static_cast<long double>(value)))
        throw std::invalid_argument("Invalid duration");

    using FloatSeconds = duration<long double>;
    using FloatTime = sys_time<FloatSeconds>;

    constexpr long double DAY_SECONDS = 86400.0L;

    long double amount = std::abs(static_cast<long double>(value));

    int direction = value < 0 ? -1 : 1;

    sys_days startDay{startDate};

    FloatTime start = time_point_cast<FloatSeconds>(startDay);
    FloatTime target = start;

    // ============================================
    // Calcul de la date finale
    // ============================================

    switch (type)
    {
        case TimeUnit::Year:
        case TimeUnit::Month:
        {
            int unitMonths = type == TimeUnit::Year ? 12 : 1;

            long double whole = std::floor(amount);
            long double fraction = amount - whole;

            if (whole > std::numeric_limits<int>::max() / unitMonths)
                throw std::out_of_range("Duration too large");

            int months = static_cast<int>(whole) * unitMonths;

            sys_days baseDay = AddMonths(
                startDay,
                direction * months
            );

            sys_days nextDay = AddMonths(
                baseDay,
                direction * unitMonths
            );

            FloatTime base = time_point_cast<FloatSeconds>(baseDay);
            FloatSeconds interval = duration_cast<FloatSeconds>(
                nextDay - baseDay
            );

            target = base + FloatSeconds{
                interval.count() * fraction
            };

            break;
        }

        case TimeUnit::Week:
            target += FloatSeconds{
                direction * amount * 7.0L * DAY_SECONDS
            };
            break;

        case TimeUnit::Day:
            target += FloatSeconds{
                direction * amount * DAY_SECONDS
            };
            break;

        case TimeUnit::Hour:
            target += FloatSeconds{
                direction * amount * 3600.0L
            };
            break;

        case TimeUnit::Minute:
            target += FloatSeconds{
                direction * amount * 60.0L
            };
            break;

        case TimeUnit::Seconde:
            target += FloatSeconds{
                direction * amount
            };
            break;

        default:
            throw std::invalid_argument("Invalid time unit");
    }

    // ============================================
    // Décomposition calendaire
    // ============================================

    sys_days targetDay = floor<days>(target);

    sys_days currentDay = startDay;

    auto CanAdvance = [&](sys_days candidate)
    {
        return direction > 0
            ? candidate <= targetDay
            : candidate >= targetDay;
    };

    long long years = 0;
    long long months = 0;

    // Années complètes
    while (true)
    {
        sys_days next = AddMonths(currentDay, direction * 12);

        if (!CanAdvance(next))
            break;

        currentDay = next;
        years++;
    }

    // Mois complets
    while (true)
    {
        sys_days next = AddMonths(currentDay, direction);

        if (!CanAdvance(next))
            break;

        currentDay = next;
        months++;
    }

    // ============================================
    // Décomposition du temps restant
    // ============================================

    FloatTime currentTime = time_point_cast<FloatSeconds>(currentDay);

    long double remaining = std::abs(
        (target - currentTime).count()
    );

    long long weeks = static_cast<long long>(
        std::floor(remaining / (7.0L * DAY_SECONDS))
    );

    remaining -= weeks * 7.0L * DAY_SECONDS;

    long long days = static_cast<long long>(
        std::floor(remaining / DAY_SECONDS)
    );

    remaining -= days * DAY_SECONDS;

    long long hours = static_cast<long long>(
        std::floor(remaining / 3600.0L)
    );

    remaining -= hours * 3600.0L;

    long long minutes = static_cast<long long>(
        std::floor(remaining / 60.0L)
    );

    remaining -= minutes * 60.0L;

    long double seconds = remaining;

    // ============================================
    // Résultat
    // ============================================

    std::stringstream ss;

    if (direction < 0)
        ss << "-";

    ss << years   << " annee(s), "
       << months  << " mois, "
       << weeks   << " semaine(s), "
       << days    << " jour(s), "
       << hours   << " heure(s), "
       << minutes << " minute(s), "
       << std::setprecision(10)
       << std::defaultfloat
       << seconds << " seconde(s)";

    return ss.str();
}
