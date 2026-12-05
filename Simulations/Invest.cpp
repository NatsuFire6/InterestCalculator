//
// Created by LA TOUR MSI DU TURFU on 14/01/2026.
//

#include "Invest.h"
#include "../WindowUtils/FormatNumber.h"

#include <iostream>
#include <fstream>
#include <algorithm>
#include <limits>
#include <cmath>
#include <stdexcept>
#include <utility>

Invest::Invest(
    double montant,
    double taux,
    bool flatTaxe,
    std::vector<std::pair<double, double>> eachIntervalOfMoreSeconds,
    std::vector<double> eachIntervalOfEarnSeconds,
    double simulationDurationSeconds)
: Montant(montant),
  Taux(taux),
  FlatTaxe(flatTaxe),
  AdditionIntervalsSeconds(std::move(eachIntervalOfMoreSeconds)),
  EarnIntervalsSeconds(std::move(eachIntervalOfEarnSeconds)),
  SimulationDurationSeconds(simulationDurationSeconds)
{
    Invesstissement(SimulationDurationSeconds);
}

void Invest::Invesstissement(double simulationDurationSeconds)
{
    constexpr long double SecondsPerYear = 365.0L * 24.0L * 60.0L * 60.0L;
    constexpr long double MaxScheduledEvents = 5'000'000.0L;

    if (!std::isfinite(Montant) || Montant < 0.0)
        throw std::invalid_argument("Le montant initial doit être positif et fini.");
    if (!std::isfinite(Taux) || Taux < 0.0 || Taux > 100.0)
        throw std::invalid_argument("Le taux annuel doit être compris entre 0 et 100 %.");
    if (!std::isfinite(simulationDurationSeconds) || simulationDurationSeconds < 0.0)
        throw std::invalid_argument("La durée de simulation doit être positive et finie.");

    for (double interval : EarnIntervalsSeconds)
    {
        if (!std::isfinite(interval) || interval <= 0.0)
            throw std::invalid_argument("Chaque intervalle de revenu doit être supérieur à zéro.");
    }
    for (const auto& addition : AdditionIntervalsSeconds)
    {
        if (!std::isfinite(addition.first) || addition.first <= 0.0
            || !std::isfinite(addition.second) || addition.second < 0.0)
            throw std::invalid_argument("Chaque ajout doit avoir un intervalle positif et un montant non négatif.");
    }

    const long double simulationDuration = simulationDurationSeconds;
    const long double timeTolerance =
        8.0L * std::numeric_limits<double>::epsilon()
        * std::max(1.0L, simulationDuration);
    long double scheduledEventCount = 0.0L;
    if (Taux > 0.0)
    {
        for (double interval : EarnIntervalsSeconds)
            scheduledEventCount += std::floor((simulationDuration + timeTolerance) / interval);
    }
    for (const auto& addition : AdditionIntervalsSeconds)
    {
        if (addition.second > 0.0)
            scheduledEventCount += std::floor((simulationDuration + timeTolerance) / addition.first);
    }
    if (scheduledEventCount > MaxScheduledEvents)
        throw std::length_error("La simulation contient trop d'événements à calculer.");

    std::vector<long double> nextEarnTimes;
    if (Taux > 0.0)
    {
        nextEarnTimes.reserve(EarnIntervalsSeconds.size());
        for (double interval : EarnIntervalsSeconds)
            nextEarnTimes.push_back(interval);
    }

    std::vector<long double> nextAdditionTimes;
    std::vector<std::size_t> scheduledAdditionIndices;
    nextAdditionTimes.reserve(AdditionIntervalsSeconds.size());
    scheduledAdditionIndices.reserve(AdditionIntervalsSeconds.size());
    for (std::size_t i = 0; i < AdditionIntervalsSeconds.size(); ++i)
    {
        if (AdditionIntervalsSeconds[i].second > 0.0)
        {
            nextAdditionTimes.push_back(AdditionIntervalsSeconds[i].first);
            scheduledAdditionIndices.push_back(i);
        }
    }

    long double allCapital = Montant;
    long double gains = 0.0L;
    long double personalInvest = allCapital;
    long double bestIncome = 0.0L;
    long double lastIncome = 0.0L;
    const long double annualRate = static_cast<long double>(Taux) / 100.0L;
    const long double infinity = std::numeric_limits<long double>::infinity();

    while (true)
    {
        long double eventTime = infinity;
        for (long double time : nextEarnTimes)
            eventTime = std::min(eventTime, time);
        for (long double time : nextAdditionTimes)
            eventTime = std::min(eventTime, time);

        if (!std::isfinite(eventTime) || eventTime > simulationDuration + timeTolerance)
            break;

        const long double eventTolerance =
            8.0L * std::numeric_limits<double>::epsilon()
            * std::max(1.0L, eventTime);

        for (std::size_t i = 0; i < nextEarnTimes.size(); ++i)
        {
            if (std::abs(nextEarnTimes[i] - eventTime) > eventTolerance)
                continue;

            const long double interval = EarnIntervalsSeconds[i];
            long double income = allCapital * annualRate * (interval / SecondsPerYear);
            if (FlatTaxe)
                income *= 0.7L;
            allCapital += income;
            gains += income;
            lastIncome = income;
            bestIncome = std::max(bestIncome, income);
            nextEarnTimes[i] += interval;

            if (!std::isfinite(allCapital) || !std::isfinite(gains))
                throw std::overflow_error("Le capital calculé dépasse la précision numérique disponible.");
        }

        for (std::size_t i = 0; i < nextAdditionTimes.size(); ++i)
        {
            if (std::abs(nextAdditionTimes[i] - eventTime) > eventTolerance)
                continue;

            const std::size_t additionIndex = scheduledAdditionIndices[i];
            const long double amount = AdditionIntervalsSeconds[additionIndex].second;
            allCapital += amount;
            personalInvest += amount;
            nextAdditionTimes[i] += AdditionIntervalsSeconds[additionIndex].first;

            if (!std::isfinite(allCapital) || !std::isfinite(personalInvest))
                throw std::overflow_error("Le capital calculé dépasse la précision numérique disponible.");
        }
    }

    auto FormatMoney = [](long double amount)
    {
        return FormatNumberToTextString(amount, 15);
    };

    InfoFlux += "\nInvestissement créé avec les paramètres : \n "
        + FormatMoney(Montant) + " euros, \n "
        + FormatNumberToTextString(Taux, 4) + "%% d'intérêts annuels perçus tous les : \n ";
    for (double intervalSeconds : EarnIntervalsSeconds)
    {
        InfoFlux += " " + FormatDuration(TimeUnit::Seconde, intervalSeconds) + ", \n ";
    }
    for (const auto& addition : AdditionIntervalsSeconds)
    {
        InfoFlux += FormatMoney(addition.second) + " euros investis en plus chaque "
            + FormatDuration(TimeUnit::Seconde, addition.first) + ", \n ";
    }
    InfoFlux += std::string(FlatTaxe ? "avec flat taxe" : "sans flat taxe") + " !"
        + "\nAu bout de " + FormatDuration(TimeUnit::Seconde, simulationDurationSeconds) + ", \n "
        + "Vous aurez " + FormatMoney(allCapital) + " euros, \n "
        + "Soit " + FormatMoney(personalInvest) + " apportés par vous et "
        + FormatMoney(gains) + " d'intérêts générés, \n "
        + "dont " + FormatMoney(lastIncome) + " lors du dernier versement, "
        + "votre meilleur versement ayant généré " + FormatMoney(bestIncome) + " !\n";
}

std::string Invest::Info()
{
    return InfoFlux;
}

void Invest::DoAllInvest() {
    std::ofstream f{"Invesstissements.txt"};
    std::string buffer;
    buffer.reserve(500'000);

    if (!f.is_open()) return;
    int i = 0;
    for (int m = 1; m <= 100; ++m) {            // 10 000 → 1 000 000 par 10 000
        const double montant = m * 10000.0;
        for (int t = 1; t <= 32; ++t) {         // 0.5 → 16.0 par 0.5
            const double taux = t * 0.5;
            ++i;
            std::cout << i << "/3200 ";
            for (int more = 1; more < 1000; ++more) { // 100 → 100 000 par 100
                const double moreEachMonth = more * 100;
                for (double e = 1; e < 60; e+=1) // 1 → 60 (5ans)
                {
                    //Invest investF{montant, taux, true, moreEachMonth, e};
                    //Invest invest{montant, taux, false, moreEachMonth, e};
                    //buffer += investF.Info();
                    //buffer += invest.Info();
                }
            }
        }
        if (buffer.size() > 200'000) {
            f << buffer;
            buffer.clear();
        }
    }
    f << buffer;
}
