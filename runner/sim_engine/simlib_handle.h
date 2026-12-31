#pragma once

#include <memory>
#include <string>
#include <vector>

#include "simulator.h"

class SimLibHandle
{
public:
    SimLibHandle(std::string name, std::string libPath);
    ~SimLibHandle();

    bool start();

    Simulator* addSimulator(const SimConfig& config);

    bool removeSimulator(int id);

    std::vector<Simulator*> simulators() const;

    const std::string& name() const;
    const std::string& libPath() const;

private:
    std::string name_;
    std::string libPath_;
    std::vector<std::unique_ptr<Simulator>> simulators_;
    int nextSimulatorId_ = 0;
};
