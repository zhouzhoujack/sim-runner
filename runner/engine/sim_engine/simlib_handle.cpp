#include "simlib_handle.h"

#include <utility>

#include "log_helper.h"

// ---------------------------------------------------------------------------
//  SimLibHandle

SimLibHandle::SimLibHandle(std::string name, std::string libPath)
    : name_(std::move(name)), 
    libPath_(std::move(libPath))
{
}

SimLibHandle::~SimLibHandle() { 
    LOGI << "Destroying SimLibHandle: " << name_;
}


Simulator* SimLibHandle::addSimulator(const SimConfig& config)
{
    int id = static_cast<int>(simulators_.size());
    auto s = std::make_unique<Simulator>(id, this, config);
    Simulator* raw = s.get();
    simulators_.push_back(std::move(s));
    return raw;
}

std::vector<Simulator*> SimLibHandle::simulators() const
{
    std::vector<Simulator*> out;
    out.reserve(simulators_.size());
    for (const auto& s : simulators_)
    {
        out.push_back(s.get());
    }
    return out;
}

const std::string& SimLibHandle::name() const { return name_; }

const std::string& SimLibHandle::libPath() const { return libPath_; }
