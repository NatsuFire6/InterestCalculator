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
    std::vector<InvestAdditionSchedule> additionSchedules,
    std::vector<InvestIncomeSchedule> incomeSchedules,
    double simulationDurationSeconds)
: Montant(montant),
  Taux(taux),
  FlatTaxe(flatTaxe),
  AdditionSchedules(std::move(additionSchedules)),
  IncomeSchedules(std::move(incomeSchedules)),
  SimulationDurationSeconds(simulationDurationSeconds)
{
    Invesstissement(SimulationDurationSeconds);
}

void Invest::Invesstissement(double simulationDurationSeconds)
{
    constexpr long double SecondsPerYear = 365.0L * 24.0L * 60.0L * 60.0L;
    constexpr long double MaxScheduledEvents = 5'000'000.0L;
    constexpr std::size_t MaxChartPoints = 10'000;

    if (!std::isfinite(Montant) || Montant < 0.0)
        throw std::invalid_argument("Le montant initial doit être positif et fini.");
    if (!std::isfinite(Taux) || Taux < 0.0 || Taux > 100.0)
        throw std::invalid_argument("Le taux annuel doit être compris entre 0 et 100 %.");
    if (!std::isfinite(simulationDurationSeconds) || simulationDurationSeconds < 0.0)
        throw std::invalid_argument("La durée de simulation doit être positive et finie.");

    for (const InvestIncomeSchedule& schedule : IncomeSchedules)
    {
        if (!std::isfinite(schedule.intervalSeconds) || schedule.intervalSeconds <= 0.0
            || !std::isfinite(schedule.startDelaySeconds) || schedule.startDelaySeconds < 0.0
            || !std::isfinite(schedule.endDelaySeconds) || schedule.endDelaySeconds < 0.0)
            throw std::invalid_argument(
                "Chaque échéancier de revenu doit avoir un intervalle positif et des délais non négatifs.");
    }
    for (const InvestAdditionSchedule& schedule : AdditionSchedules)
    {
        if (!std::isfinite(schedule.intervalSeconds) || schedule.intervalSeconds <= 0.0
            || !std::isfinite(schedule.amount) || schedule.amount < 0.0
            || !std::isfinite(schedule.startDelaySeconds) || schedule.startDelaySeconds < 0.0
            || !std::isfinite(schedule.endDelaySeconds) || schedule.endDelaySeconds < 0.0)
            throw std::invalid_argument("Chaque ajout doit avoir un intervalle positif, un montant non négatif et des délais valides.");
    }

    const long double simulationDuration = simulationDurationSeconds;
    const long double maxDouble = std::numeric_limits<double>::max();
    const long double timeTolerance =
        8.0L * std::numeric_limits<double>::epsilon()
        * std::max(1.0L, simulationDuration);
    const long double infinity = std::numeric_limits<long double>::infinity();

    auto GetScheduleWindow = [&](double startDelaySeconds, double endDelaySeconds,
                                 bool startAtSimulationStart, bool endAtSimulationEnd)
    {
        const long double start = startAtSimulationStart
            ? 0.0L
            : static_cast<long double>(startDelaySeconds);
        const long double end = endAtSimulationEnd || start >= simulationDuration
            ? simulationDuration
            : start + std::min(
                static_cast<long double>(endDelaySeconds), simulationDuration - start);
        return std::pair<long double, long double>{start, end};
    };

    auto CountScheduleEvents = [&](double intervalSeconds, long double start, long double end,
                                   bool firstEventAtStart)
    {
        if (start > simulationDuration + timeTolerance || end < start)
            return 0.0L;
        const long double interval = intervalSeconds;
        if (!firstEventAtStart
            && (start >= simulationDuration
                || interval > simulationDuration - start + timeTolerance))
            return 0.0L;
        const long double firstEvent = firstEventAtStart ? start : start + interval;
        const long double lastEvent = std::min(end, simulationDuration);
        if (firstEvent > lastEvent + timeTolerance)
            return 0.0L;
        return std::floor((lastEvent - firstEvent + timeTolerance) / interval) + 1.0L;
    };

    long double scheduledEventCount = 0.0L;
    if (Taux > 0.0)
    {
        for (const InvestIncomeSchedule& schedule : IncomeSchedules)
        {
            const auto window = GetScheduleWindow(
                schedule.startDelaySeconds, schedule.endDelaySeconds,
                schedule.startAtSimulationStart, schedule.endAtSimulationEnd);
            scheduledEventCount += CountScheduleEvents(
                schedule.intervalSeconds, window.first, window.second, false);
        }
    }
    for (const InvestAdditionSchedule& schedule : AdditionSchedules)
    {
        if (schedule.amount > 0.0)
        {
            const auto window = GetScheduleWindow(
                schedule.startDelaySeconds, schedule.endDelaySeconds,
                schedule.startAtSimulationStart, schedule.endAtSimulationEnd);
            scheduledEventCount += CountScheduleEvents(
                schedule.intervalSeconds, window.first, window.second, true);
        }
    }
    if (scheduledEventCount > MaxScheduledEvents)
        throw std::length_error("La simulation contient trop d'événements à calculer.");

    SimulationResult = {};
    SimulationResult.initialCapital = Montant;
    SimulationResult.annualRatePercent = Taux;
    SimulationResult.durationSeconds = simulationDurationSeconds;
    SimulationResult.flatTax = FlatTaxe;
    SimulationResult.incomeSchedules = IncomeSchedules;
    SimulationResult.additionSchedules = AdditionSchedules;

    std::vector<long double> nextEarnTimes;
    std::vector<long double> earnEndTimes;
    if (Taux > 0.0)
    {
        nextEarnTimes.reserve(IncomeSchedules.size());
        earnEndTimes.reserve(IncomeSchedules.size());
        for (const InvestIncomeSchedule& schedule : IncomeSchedules)
        {
            const auto window = GetScheduleWindow(
                schedule.startDelaySeconds, schedule.endDelaySeconds,
                schedule.startAtSimulationStart, schedule.endAtSimulationEnd);
            const long double interval = schedule.intervalSeconds;
            const long double firstEvent = window.first >= simulationDuration
                || interval > simulationDuration - window.first + timeTolerance
                ? infinity
                : window.first + interval;
            nextEarnTimes.push_back(
                firstEvent <= window.second + timeTolerance ? firstEvent : infinity);
            earnEndTimes.push_back(window.second);
        }
    }

    std::vector<long double> nextAdditionTimes;
    std::vector<long double> additionEndTimes;
    std::vector<std::size_t> scheduledAdditionIndices;
    nextAdditionTimes.reserve(AdditionSchedules.size());
    additionEndTimes.reserve(AdditionSchedules.size());
    scheduledAdditionIndices.reserve(AdditionSchedules.size());
    for (std::size_t i = 0; i < AdditionSchedules.size(); ++i)
    {
        if (AdditionSchedules[i].amount > 0.0)
        {
            const InvestAdditionSchedule& schedule = AdditionSchedules[i];
            const auto window = GetScheduleWindow(
                schedule.startDelaySeconds, schedule.endDelaySeconds,
                schedule.startAtSimulationStart, schedule.endAtSimulationEnd);
            const long double firstEvent = window.first > simulationDuration + timeTolerance
                ? infinity
                : window.first;
            nextAdditionTimes.push_back(
                firstEvent <= window.second + timeTolerance ? firstEvent : infinity);
            additionEndTimes.push_back(window.second);
            scheduledAdditionIndices.push_back(i);
        }
    }

    long double allCapital = Montant;
    long double gains = 0.0L;
    long double personalInvest = allCapital;
    long double capitalWithoutAdditionalContributions = Montant;
    long double gainsWithoutAdditionalContributions = 0.0L;
    long double bestIncome = 0.0L;
    long double bestIncomeWithoutAdditionalContributions = 0.0L;
    long double lastIncome = 0.0L;
    long double lastIncomeWithoutAdditionalContributions = 0.0L;
    long double minimumIncome = infinity;
    long double minimumIncomeWithoutAdditionalContributions = infinity;
    long double meanIncome = 0.0L;
    long double meanIncomeWithoutAdditionalContributions = 0.0L;
    long double incomeM2 = 0.0L;
    long double incomeM2WithoutAdditionalContributions = 0.0L;
    long double maximumContribution = 0.0L;
    std::size_t incomePaymentCount = 0;
    std::size_t contributionPaymentCount = 0;
    std::size_t processedEvents = 0;
    const long double annualRate = static_cast<long double>(Taux) / 100.0L;
    const std::size_t sampleInterval = std::max<std::size_t>(
        1, static_cast<std::size_t>(std::ceil(
            scheduledEventCount / static_cast<long double>(MaxChartPoints - 2))));
    std::size_t nextSampleAt = sampleInterval;

    auto ToChartValue = [&](long double value)
    {
        if (!std::isfinite(value) || std::abs(value) > maxDouble)
            throw std::overflow_error("Une valeur dépasse la plage représentable par les graphiques.");
        return static_cast<double>(value);
    };

    auto AdvanceScheduledTime = [&](long double& nextTime, double intervalSeconds,
                                    long double endTime)
    {
        const long double interval = intervalSeconds;
        if (!std::isfinite(nextTime) || nextTime > endTime + timeTolerance
            || interval > endTime - nextTime + timeTolerance)
        {
            nextTime = infinity;
            return;
        }
        nextTime += interval;
        if (nextTime > endTime + timeTolerance
            || nextTime > simulationDuration + timeTolerance)
            nextTime = infinity;
    };

    auto AppendDataPoint = [&](long double time, long double income, long double contribution,
                               long double incomeWithoutAdditionalContributions)
    {
        SimulationResult.timeline.push_back({
            ToChartValue(std::min(time, simulationDuration) / SecondsPerYear),
            ToChartValue(allCapital),
            ToChartValue(personalInvest),
            ToChartValue(gains),
            ToChartValue(income),
            ToChartValue(contribution),
            ToChartValue(Montant),
            ToChartValue(capitalWithoutAdditionalContributions),
            ToChartValue(gainsWithoutAdditionalContributions),
            ToChartValue(incomeWithoutAdditionalContributions)
        });
    };

    AppendDataPoint(0.0L, 0.0L, 0.0L, 0.0L);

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

        long double incomeAtEvent = 0.0L;
        long double incomeWithoutAdditionalContributionsAtEvent = 0.0L;
        long double contributionAtEvent = 0.0L;
        for (std::size_t i = 0; i < nextEarnTimes.size(); ++i)
        {
            if (std::abs(nextEarnTimes[i] - eventTime) > eventTolerance)
                continue;

            const long double interval = IncomeSchedules[i].intervalSeconds;
            long double income = allCapital * annualRate * (interval / SecondsPerYear);
            long double incomeWithoutAdditionalContributions =
                capitalWithoutAdditionalContributions * annualRate * (interval / SecondsPerYear);
            if (FlatTaxe)
            {
                income *= 0.7L;
                incomeWithoutAdditionalContributions *= 0.7L;
            }
            allCapital += income;
            gains += income;
            capitalWithoutAdditionalContributions += incomeWithoutAdditionalContributions;
            gainsWithoutAdditionalContributions += incomeWithoutAdditionalContributions;
            lastIncome = income;
            lastIncomeWithoutAdditionalContributions = incomeWithoutAdditionalContributions;
            bestIncome = std::max(bestIncome, income);
            bestIncomeWithoutAdditionalContributions =
                std::max(bestIncomeWithoutAdditionalContributions, incomeWithoutAdditionalContributions);
            minimumIncome = std::min(minimumIncome, income);
            minimumIncomeWithoutAdditionalContributions =
                std::min(minimumIncomeWithoutAdditionalContributions, incomeWithoutAdditionalContributions);
            ++incomePaymentCount;
            const long double delta = income - meanIncome;
            meanIncome += delta / static_cast<long double>(incomePaymentCount);
            incomeM2 += delta * (income - meanIncome);
            const long double baselineDelta =
                incomeWithoutAdditionalContributions - meanIncomeWithoutAdditionalContributions;
            meanIncomeWithoutAdditionalContributions +=
                baselineDelta / static_cast<long double>(incomePaymentCount);
            incomeM2WithoutAdditionalContributions += baselineDelta
                * (incomeWithoutAdditionalContributions - meanIncomeWithoutAdditionalContributions);
            incomeAtEvent += income;
            incomeWithoutAdditionalContributionsAtEvent += incomeWithoutAdditionalContributions;
            ++processedEvents;
            AdvanceScheduledTime(nextEarnTimes[i], IncomeSchedules[i].intervalSeconds,
                                 earnEndTimes[i]);

            if (!std::isfinite(allCapital) || !std::isfinite(gains)
                || !std::isfinite(capitalWithoutAdditionalContributions)
                || !std::isfinite(gainsWithoutAdditionalContributions))
                throw std::overflow_error("Le capital calculé dépasse la précision numérique disponible.");
        }

        for (std::size_t i = 0; i < nextAdditionTimes.size(); ++i)
        {
            if (std::abs(nextAdditionTimes[i] - eventTime) > eventTolerance)
                continue;

            const std::size_t additionIndex = scheduledAdditionIndices[i];
            const InvestAdditionSchedule& schedule = AdditionSchedules[additionIndex];
            const long double amount = schedule.amount;
            allCapital += amount;
            personalInvest += amount;
            maximumContribution = std::max(maximumContribution, amount);
            ++contributionPaymentCount;
            contributionAtEvent += amount;
            ++processedEvents;
            AdvanceScheduledTime(nextAdditionTimes[i], schedule.intervalSeconds,
                                 additionEndTimes[i]);

            if (!std::isfinite(allCapital) || !std::isfinite(personalInvest))
                throw std::overflow_error("Le capital calculé dépasse la précision numérique disponible.");
        }

        if (processedEvents >= nextSampleAt)
        {
            AppendDataPoint(eventTime, incomeAtEvent, contributionAtEvent,
                            incomeWithoutAdditionalContributionsAtEvent);
            nextSampleAt = (processedEvents / sampleInterval + 1) * sampleInterval;
        }
    }

    AppendDataPoint(simulationDuration, 0.0L, 0.0L, 0.0L);

    SimulationResult.finalCapital = ToChartValue(allCapital);
    SimulationResult.finalCapitalWithoutAdditionalContributions =
        ToChartValue(capitalWithoutAdditionalContributions);
    SimulationResult.totalContributions = ToChartValue(personalInvest);
    SimulationResult.totalAdditionalContributions = ToChartValue(personalInvest - Montant);
    SimulationResult.totalInterest = ToChartValue(gains);
    SimulationResult.totalInterestWithoutAdditionalContributions =
        ToChartValue(gainsWithoutAdditionalContributions);
    SimulationResult.minimumIncome = incomePaymentCount == 0 ? 0.0 : ToChartValue(minimumIncome);
    SimulationResult.minimumIncomeWithoutAdditionalContributions =
        incomePaymentCount == 0 ? 0.0 : ToChartValue(minimumIncomeWithoutAdditionalContributions);
    SimulationResult.averageIncome = incomePaymentCount == 0 ? 0.0 : ToChartValue(meanIncome);
    SimulationResult.averageIncomeWithoutAdditionalContributions =
        incomePaymentCount == 0 ? 0.0 : ToChartValue(meanIncomeWithoutAdditionalContributions);
    SimulationResult.maximumIncome = ToChartValue(bestIncome);
    SimulationResult.maximumIncomeWithoutAdditionalContributions =
        ToChartValue(bestIncomeWithoutAdditionalContributions);
    SimulationResult.lastIncome = ToChartValue(lastIncome);
    SimulationResult.lastIncomeWithoutAdditionalContributions =
        ToChartValue(lastIncomeWithoutAdditionalContributions);
    SimulationResult.incomeStandardDeviation = incomePaymentCount == 0
        ? 0.0
        : ToChartValue(std::sqrt(incomeM2 / static_cast<long double>(incomePaymentCount)));
    SimulationResult.incomeStandardDeviationWithoutAdditionalContributions = incomePaymentCount == 0
        ? 0.0
        : ToChartValue(std::sqrt(incomeM2WithoutAdditionalContributions
            / static_cast<long double>(incomePaymentCount)));
    SimulationResult.averageContribution = contributionPaymentCount == 0
        ? 0.0
        : ToChartValue((personalInvest - Montant)
            / static_cast<long double>(contributionPaymentCount));
    SimulationResult.maximumContribution = ToChartValue(maximumContribution);
    SimulationResult.incomePaymentCount = incomePaymentCount;
    SimulationResult.contributionPaymentCount = contributionPaymentCount;
    SimulationResult.returnOnContributionsPercent = personalInvest == 0.0L
        ? 0.0
        : ToChartValue(gains / personalInvest * 100.0L);

    if (Montant > 0.0 && personalInvest == Montant && simulationDurationSeconds > 0.0)
    {
        const long double annualizedReturn =
            (std::pow(allCapital / Montant, SecondsPerYear / simulationDuration) - 1.0L) * 100.0L;
        if (std::isfinite(annualizedReturn) && std::abs(annualizedReturn) <= maxDouble)
        {
            SimulationResult.annualizedReturnPercent = ToChartValue(annualizedReturn);
            SimulationResult.hasAnnualizedReturn = true;
        }
    }

    auto FormatMoney = [](long double amount)
    {
        return FormatNumberToTextString(amount, 15);
    };

    InfoFlux += "\nInvestissement créé avec les paramètres : \n "
        + FormatMoney(Montant) + " euros, \n "
        + FormatNumberToTextString(Taux, 4) + "%% d'intérêts annuels perçus tous les : \n ";
    for (const InvestIncomeSchedule& schedule : IncomeSchedules)
    {
        InfoFlux += " " + FormatDuration(TimeUnit::Seconde, schedule.intervalSeconds)
            + " (début après "
            + FormatDuration(TimeUnit::Seconde, schedule.startAtSimulationStart
                ? 0.0 : schedule.startDelaySeconds)
            + ", fin "
            + (schedule.endAtSimulationEnd
                ? "avec la simulation"
                : "après " + FormatDuration(TimeUnit::Seconde, schedule.endDelaySeconds)
                    + " depuis le début des gains")
            + "), \n ";
    }
    for (const InvestAdditionSchedule& schedule : AdditionSchedules)
    {
        InfoFlux += FormatMoney(schedule.amount) + " euros investis en plus chaque "
            + FormatDuration(TimeUnit::Seconde, schedule.intervalSeconds)
            + " (début après "
            + FormatDuration(TimeUnit::Seconde, schedule.startAtSimulationStart
                ? 0.0 : schedule.startDelaySeconds)
            + ", fin "
            + (schedule.endAtSimulationEnd
                ? "avec la simulation"
                : "après " + FormatDuration(TimeUnit::Seconde, schedule.endDelaySeconds)
                    + " depuis le début des ajouts")
            + "), \n ";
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

const InvestSimulationResult& Invest::Result() const
{
    return SimulationResult;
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
                    //Invest investF{montant, taux, true, {{e, moreEachMonth}}, {{e}}};
                    //Invest invest{montant, taux, false, {{e, moreEachMonth}}, {{e}}};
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
