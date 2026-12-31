#include "simlib_handle.h"

#include <algorithm>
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
    const int id = nextSimulatorId_++;
    auto s = std::make_unique<Simulator>(id, this, config);
    Simulator* raw = s.get();
    simulators_.push_back(std::move(s));
    return raw;
}

bool SimLibHandle::removeSimulator(int id)
{
    auto it = std::find_if(simulators_.begin(), simulators_.end(), 
                            [id](const std::unique_ptr<Simulator>& s) {
                               return s->id() == id;
                           });
    if (it == simulators_.end())
        return false;

    simulators_.erase(it);
    return true;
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
