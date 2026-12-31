#include "simlib_manager.h"

#include "log_helper.h"

// ---------------------------------------------------------------------------
//  SimLibManager

SimLibManager::SimLibManager() {}

SimLibManager::~SimLibManager()
{
    LOGI << "enter Destroying SimLibManager";
    sim_handles_.clear();
    LOGI << "leave Destroying SimLibManager";
}

SimLibHandle* SimLibManager::addSimLib(const std::string& name, const std::string& libPath)
{
    if (sim_handles_.count(name))
    {
        return nullptr;  // duplicate name
    }
    auto h = std::make_unique<SimLibHandle>(name, libPath);
    SimLibHandle* raw = h.get();
    sim_handles_[name] = std::move(h);
    return raw;
}

bool SimLibManager::removeSimLib(const std::string& name)
{
    auto it = sim_handles_.find(name);
    if (it == sim_handles_.end())
        return false;

    sim_handles_.erase(it);
    return true;
}

SimLibHandle* SimLibManager::get(const std::string& name)
{
    auto it = sim_handles_.find(name);
    return it != sim_handles_.end() ? it->second.get() : nullptr;
}

std::vector<SimLibHandle*> SimLibManager::handles()
{
    std::vector<SimLibHandle*> out;
    out.reserve(sim_handles_.size());
    for (auto& kv : sim_handles_)
    {
        out.push_back(kv.second.get());
    }
    return out;
}
