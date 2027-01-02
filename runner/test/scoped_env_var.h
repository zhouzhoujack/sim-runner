#pragma once

#include <cstdlib>
#include <stdexcept>
#include <string>

namespace test_support {

class ScopedEnvVar
{
public:
    ScopedEnvVar(const char* name, const char* value) : name_(name)
    {
        const char* old = std::getenv(name);
        if (old)
        {
            hadOld_ = true;
            old_ = old;
        }
        if (::setenv(name, value, 1) != 0)
            throw std::runtime_error("setenv failed for " + name_);
    }

    ScopedEnvVar(const ScopedEnvVar&) = delete;
    ScopedEnvVar& operator=(const ScopedEnvVar&) = delete;

    ~ScopedEnvVar()
    {
        if (hadOld_)
            setenv(name_.c_str(), old_.c_str(), 1);
        else
            unsetenv(name_.c_str());
    }

private:
    std::string name_;
    std::string old_;
    bool hadOld_ = false;
};

} // namespace test_support
