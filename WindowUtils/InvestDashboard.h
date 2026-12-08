#pragma once

#include "../Simulations/Invest.h"

#include <array>
#include <string>
#include <vector>

struct InvestDashboardMarker
{
    std::string name;
    double timeSeconds = 0.0;
};

class InvestDashboard
{
public:
    void AddSimulation(InvestSimulationResult result, std::string name = {});
    void Draw(bool* open);

private:
    std::vector<InvestSimulationResult> simulations_;
    std::vector<std::array<InvestSimulationResult, 3>> additionComparisons_;
    std::vector<std::vector<std::array<InvestSimulationResult, 3>>> individualAdditionComparisons_;
    std::vector<bool> hiddenSimulations_;
    std::vector<InvestDashboardMarker> markers_;
    double markerInputSeconds_ = 0.0;
    char markerInputName_[128]{};
    std::size_t nextSimulationNumber_ = 1;
    bool markerUnitsOnSameLine_ = false;
    bool markerLayoutMaster_ = false;
};
