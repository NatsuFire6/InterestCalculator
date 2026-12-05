#pragma once

#include "../Simulations/Invest.h"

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
    void Draw(bool* open, bool unitsOnSameLine);

private:
    std::vector<InvestSimulationResult> simulations_;
    std::vector<bool> hiddenSimulations_;
    std::vector<InvestDashboardMarker> markers_;
    double markerInputSeconds_ = 0.0;
    char markerInputName_[128]{};
    std::size_t nextSimulationNumber_ = 1;
};
