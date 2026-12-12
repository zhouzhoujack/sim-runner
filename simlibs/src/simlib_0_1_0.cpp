#include "simlib_api.h"

#include <toolkit/lkGLog.h>

#include <boost/geometry.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <thread>

#define SIMLIB_NAME "simlib"
#define SIMLIB_VERSION "0.1.0"

// total ticks of the mock job (1 tick == 1 second)
static constexpr int kSimTotalTicks = 20;

inline std::string logTag(){
    std::string tag = std::string("[") + SIMLIB_NAME + " v" + SIMLIB_VERSION + "] ";
    return tag;
}

static const SimLibInfo kInfo = {SIMLIB_NAME, SIMLIB_VERSION};

static const SimParams kDefaultParams = {
    14,             // node_nm
};

// ---------------------------------------------------------------------------
//  SimulationImpl implementations

class SimulationImpl
{
public:
    // Singleton accessor — lazily creates the single instance on first use.
    static SimulationImpl *instance()
    {
        static SimulationImpl impl;  // lives for the whole library lifetime
        return &impl;
    }

    // --- library metadata ---
    const SimLibInfo *info() const { return &kInfo; }

    // --- runtime parameter configuration (工艺参数下发) ---
    bool setParams(const SimParams* params);

    // --- extended configuration hooks (previously no-op stubs) ---
    bool setDbuu(double dbuu);
    bool setPattern(const LayoutPolysMap *pattern);
    bool setSimBox(const SimBox *sim_box);

    // --- simulation entry points ---
    bool doSimulation();
    bool getIntensity(const std::vector<double>& xVec, const std::vector<double>& yVec, std::vector<double>* rVec);
    bool getContourPolys(SimPolygons& polys);
    bool getSliceData(const std::vector<double>& pxVec, const std::vector<double>& pyVec,
                               std::vector<double>& ils, std::vector<bool>& statusVec);

    // --- manual interrupt / progress ---
    void requestCancel();
    bool getProgress(int* cur, int* total) const;

private:
    // --- mock optical model ---
    double aerialIntensity(const SimPoint& p) const;

    std::atomic<bool> cancel_{false};        // manual-interrupt flag
    std::atomic<int>  progress_{0};          // finished ticks (0..kSimTotalTicks)

    SimParams params_ = kDefaultParams;  // runtime-tunable model parameters
    double dbuu_ = 0.0;                  // design DBU (um per layout unit)
    LayoutPolysMap pattern_;             // configured layout pattern
    SimBox sim_box_{};                   // configured simulation box
};

bool SimulationImpl::setDbuu(double dbuu)
{
    dbuu_ = dbuu;
    LOGI << logTag() << "set dbuu: " << dbuu_;
    return true;
}

bool SimulationImpl::setPattern(const LayoutPolysMap *pattern)
{
    if (!pattern) 
        return false;

    pattern_ = *pattern;
    
    LOGI << logTag() << "set pattern (layers=" << pattern->size() << ")";

    return true;
}

bool SimulationImpl::setSimBox(const SimBox *sim_box)
{
    if (!sim_box) 
        return false;

    sim_box_ = *sim_box;
    LOGI << logTag() << "set sim box: min=("
         << sim_box->min_corner().x() << "," << sim_box->min_corner().y()
         << "), max=(" << sim_box->max_corner().x() << ","
         << sim_box->max_corner().y() << ")";
    
    return true;
}

bool SimulationImpl::setParams(const SimParams* params)
{
    params_ = params ? *params : kDefaultParams;
    LOGI << logTag() << "params set: node=" << params_.node_nm
         << "nm, delay_coef=" << params_.delay_coef
         << ", power_coef=" << params_.power_coef
         << ", area_coef=" << params_.area_coef
         << ", factor=" << params_.factor;
    return true;
}

bool SimulationImpl::doSimulation()
{
    // reset any stale cancel from a previous run
    cancel_.store(false);

    LOGI << logTag() << "doSimulation start: node=" << params_.node_nm
            << "nm, dbuu=" << dbuu_ << ", sim_box min=("
            << sim_box_.min_corner().x() << "," << sim_box_.min_corner().y()
            << "), max=(" << sim_box_.max_corner().x() << ","
            << sim_box_.max_corner().y() << ")";

    // do time-consuming simulation here; publish progress each tick
    int count = 0;
    progress_.store(0);
    while (!cancel_.load())
    {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        ++count;
        progress_.store(count);
        if (count >= kSimTotalTicks)
            break;
    }

    if (cancel_.load())
    {
        cancel_.store(false);  // consume the cancel request
        progress_.store(count);
        LOGI << logTag() << "doSimulation aborted by manual interrupt (ticks=" << count << ")";
        return false;
    }

    progress_.store(kSimTotalTicks);
    LOGI << logTag() << "doSimulation completed (ticks=" << count << "s)";
    return true;
}

void SimulationImpl::requestCancel()
{
    cancel_.store(true);
    LOGI << logTag() << "manual interrupt requested (cancel flag set)";
}

bool SimulationImpl::getProgress(int* cur, int* total) const
{
    if (cur)   *cur   = progress_.load();
    if (total) *total = kSimTotalTicks;
    return true;
}


// ---------------------------------------------------------------------------
//  Mock optical model: "simulated" result computation
//
//  The three query hooks below emulate a lithography simulation result derived
//  from the configured layout pattern (pattern_) and process node (params_):
//    * aerial intensity  = 1.0 inside a drawn shape, gaussian-like falloff
//                          (blur ~ node) outside its edge;
//    * contours          = pattern shapes as the threshold-0.5 region;
//    * slice data        = intensity sampled along a given line.
// ---------------------------------------------------------------------------

double SimulationImpl::aerialIntensity(const SimPoint& p) const
{
    // blur width in um, roughly proportional to the process node
    const double blur = (params_.node_nm > 0 ? params_.node_nm : 14.0) * 0.001 * 0.5;

    double dmin = std::numeric_limits<double>::max();
    for (const auto& layerIt : pattern_)
    {
        for (const auto& dtIt : layerIt.second)
        {
            for (const SimPolygon& poly : dtIt.second)
            {
                // inside a shape (or on its edge) -> full intensity
                if (boost::geometry::covered_by(p, poly))
                    return 1.0;
                const double d = boost::geometry::distance(p, poly);
                if (d < dmin) dmin = d;
            }
        }
    }

    // no pattern configured -> nothing printed
    if (dmin == std::numeric_limits<double>::max())
        return 0.0;

    const double x = dmin / blur;
    return std::exp(-x * x);
}

bool SimulationImpl::getIntensity(const std::vector<double>& xVec, const std::vector<double>& yVec, std::vector<double>* rVec)
{
    if (!rVec)
        return false;

    const size_t n = std::min(xVec.size(), yVec.size());
    rVec->clear();
    rVec->reserve(n);
    for (size_t i = 0; i < n; ++i)
        rVec->push_back(aerialIntensity(SimPoint(xVec[i], yVec[i])));

    LOGI << logTag() << "getIntensity: samples=" << n;
    return true;
}

bool SimulationImpl::getContourPolys(SimPolygons& polys)
{
    polys.clear();
    for (const auto& layerIt : pattern_)
    {
        for (const auto& dtIt : layerIt.second)
        {
            for (const SimPolygon& poly : dtIt.second)
                polys.push_back(poly);
        }
    }

    LOGI << logTag() << "getContourPolys: contours=" << polys.size();
    return true;
}

bool SimulationImpl::getSliceData(const std::vector<double>& pxVec, const std::vector<double>& pyVec,
                               std::vector<double>& ils, std::vector<bool>& statusVec)
{
    const size_t n = std::min(pxVec.size(), pyVec.size());
    ils.resize(n);
    statusVec.resize(n);
    for (size_t i = 0; i < n; ++i)
    {
        ils[i] = aerialIntensity(SimPoint(pxVec[i], pyVec[i]));
        statusVec[i] = true;
    }

    LOGI << logTag() << "getSliceData: points=" << n;
    return true;
}


// ---------------------------------------------------------------------------
//  SIM_EXTERN_C ABI entry points — thin wrappers over the singleton.


SIM_EXTERN_C const SimLibInfo *sim_lib_info(void) { return SimulationImpl::instance()->info(); }

SIM_EXTERN_C bool set_dbuu(double dbuu) { 
    return SimulationImpl::instance()->setDbuu(dbuu); 
}

SIM_EXTERN_C bool set_pattern(const LayoutPolysMap *pattern)
{
    return SimulationImpl::instance()->setPattern(pattern);
}

SIM_EXTERN_C bool set_sim_box(const SimBox *sim_box)
{
    return SimulationImpl::instance()->setSimBox(sim_box);
}

SIM_EXTERN_C bool sim_lib_set_params(const SimParams* params)
{
    return SimulationImpl::instance()->setParams(params);
}

SIM_EXTERN_C bool do_simulation()
{
    return SimulationImpl::instance()->doSimulation();
}

SIM_EXTERN_C void request_cancel(void)
{
    SimulationImpl::instance()->requestCancel();
}

SIM_EXTERN_C bool get_progress(int* cur, int* total)
{
    return SimulationImpl::instance()->getProgress(cur, total);
}

SIM_EXTERN_C bool get_intensity(const std::vector<double>& xVec, const std::vector<double>& yVec, std::vector<double>* rVec)
{
    return SimulationImpl::instance()->getIntensity(xVec, yVec, rVec);
}

SIM_EXTERN_C bool get_contour_polys(SimPolygons* polys)
{
    return SimulationImpl::instance()->getContourPolys(*polys);
}

SIM_EXTERN_C bool get_slice_data(const std::vector<double>& pxVec, const std::vector<double>& pyVec,
                                 std::vector<double>* ils, std::vector<bool>* statusVec)
{
    return SimulationImpl::instance()->getSliceData(pxVec, pyVec, *ils, *statusVec);
}

