#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "simlib_handle.h"

class SimLibManager
{
public:
    SimLibManager();

    ~SimLibManager();

    SimLibHandle* addSimLib(const std::string& name, const std::string& libPath);

    SimLibHandle* get(const std::string& name);

    std::vector<SimLibHandle*> handles();

private:
    std::map<std::string, std::unique_ptr<SimLibHandle>> sim_handles_;
};
