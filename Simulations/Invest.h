//
// Created by LA TOUR MSI DU TURFU on 14/01/2026.
//
#ifndef UNTITLED_INVEST_H
#define UNTITLED_INVEST_H
#include <string>
#include <unordered_map>
#include <vector>

class Invest {
    public:
        Invest() = delete;
        Invest(double montant, double taux, bool flatTaxe = true,
               std::vector<std::pair<double, double>> eachIntervalOfMoreSeconds = {{2592000, 0}},
               std::vector<double> eachIntervalOfEarnSeconds = {2592000},
               double simulationDurationSeconds = 31536000);

        std::string Info();
        static void DoAllInvest();

    private:
        double Montant;
        double Taux;
        bool FlatTaxe;
        std::vector<std::pair<double, double>> AdditionIntervalsSeconds;
        std::vector<double> EarnIntervalsSeconds;
        double SimulationDurationSeconds;
        std::string InfoFlux;

        void Invesstissement(double simulationDurationSeconds);

};
#endif
