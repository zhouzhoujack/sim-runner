// Test-only library. The worker stays alive and writes a valid result after
// getIntensity's 30 s deadline, so a subsequent SHM operation would race it.
#include "simlib_api.h"

#include <chrono>
#include <thread>

SIM_EXTERN_C const SimLibInfo* sim_lib_info()
{
    static const SimLibInfo info{"late_reply", "test"};
    return &info;
}

SIM_EXTERN_C bool set_dbuu(double) { return true; }
SIM_EXTERN_C bool set_pattern(const LayoutPolysMap* layout) { return layout != nullptr; }

SIM_EXTERN_C bool get_intensity(const std::vector<double>& xs, const std::vector<double>&,
                                std::vector<double>* result)
{
    std::this_thread::sleep_for(std::chrono::seconds(31));
    result->assign(xs.size(), 1.0);
    return true;
}
