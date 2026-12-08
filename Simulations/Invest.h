//
// Created by LA TOUR MSI DU TURFU on 14/01/2026.
//
#ifndef UNTITLED_INVEST_H
#define UNTITLED_INVEST_H
#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

struct InvestIncomeSchedule
{
    double intervalSeconds = 0.0;
    double startDelaySeconds = 0.0;
    double endDelaySeconds = 0.0;
    bool startAtSimulationStart = true;
    bool endAtSimulationEnd = true;

    bool operator==(const InvestIncomeSchedule&) const = default;
};

struct InvestAdditionSchedule
{
    double intervalSeconds = 0.0;
    double amount = 0.0;
    double startDelaySeconds = 0.0;
    double endDelaySeconds = 0.0;
    bool startAtSimulationStart = true;
    bool endAtSimulationEnd = true;

    bool operator==(const InvestAdditionSchedule&) const = default;
};

struct InvestDataPoint
{
    double elapsedYears = 0.0;
    double totalCapital = 0.0;
    double totalContributions = 0.0;
    double accumulatedInterest = 0.0;
    double incomeAtEvent = 0.0;
    double contributionAtEvent = 0.0;
    double totalContributionsWithoutAdditionalContributions = 0.0;
    double totalCapitalWithoutAdditionalContributions = 0.0;
    double accumulatedInterestWithoutAdditionalContributions = 0.0;
    double incomeWithoutAdditionalContributionsAtEvent = 0.0;
};

struct InvestSimulationResult
{
    std::string name;
    double initialCapital = 0.0;
    double annualRatePercent = 0.0;
    double durationSeconds = 0.0;
    bool flatTax = false;
    bool isAdditionComparison = false;
    int additionComparisonScenario = -1;
    int comparedAdditionIndex = -1;
    std::vector<InvestIncomeSchedule> incomeSchedules;
    std::vector<InvestAdditionSchedule> additionSchedules;
    double finalCapital = 0.0;
    double finalCapitalWithoutAdditionalContributions = 0.0;
    double totalContributions = 0.0;
    double totalAdditionalContributions = 0.0;
    double totalInterest = 0.0;
    double totalInterestWithoutAdditionalContributions = 0.0;
    double averageIncome = 0.0;
    double averageIncomeWithoutAdditionalContributions = 0.0;
    double minimumIncome = 0.0;
    double minimumIncomeWithoutAdditionalContributions = 0.0;
    double maximumIncome = 0.0;
    double maximumIncomeWithoutAdditionalContributions = 0.0;
    double lastIncome = 0.0;
    double lastIncomeWithoutAdditionalContributions = 0.0;
    double incomeStandardDeviation = 0.0;
    double incomeStandardDeviationWithoutAdditionalContributions = 0.0;
    double averageContribution = 0.0;
    double maximumContribution = 0.0;
    double returnOnContributionsPercent = 0.0;
    double annualizedReturnPercent = 0.0;
    std::size_t incomePaymentCount = 0;
    std::size_t contributionPaymentCount = 0;
    bool hasAnnualizedReturn = false;
    std::vector<InvestDataPoint> timeline;
};

class Invest {
    public:
        Invest() = delete;
        Invest(double montant, double taux, bool flatTaxe = true,
               std::vector<InvestAdditionSchedule> additionSchedules =
                   {{2592000, 0.0, 0.0, 0.0, true, true}},
               std::vector<InvestIncomeSchedule> incomeSchedules =
                   {{2592000, 0.0, 0.0, true, true}},
               double simulationDurationSeconds = 31536000);

        std::string Info();
        const InvestSimulationResult& Result() const;
        static void DoAllInvest();

    private:
        double Montant;
        double Taux;
        bool FlatTaxe;
        std::vector<InvestAdditionSchedule> AdditionSchedules;
        std::vector<InvestIncomeSchedule> IncomeSchedules;
        double SimulationDurationSeconds;
        std::string InfoFlux;
        InvestSimulationResult SimulationResult;

        void Invesstissement(double simulationDurationSeconds);

};
#endif
