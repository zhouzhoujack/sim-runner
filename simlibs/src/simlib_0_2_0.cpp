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
#define SIMLIB_VERSION "0.2.0"

// ============================================================================
// 0.2.0 与 0.1.0 是同一 ABI 下的两个 .so 版本。为体现“不同版本”，模型层刻意拉开
// 差异（而非简单拷贝 0.1.0）：
//   * 工艺代差：0.1.0 默认 14nm，0.2.0 默认 7nm → 光学模糊半径更小、成像更锐利，
//     同一版图下 intensity/slice 的统计结果与 0.1.0 不同；
//   * 计算节奏：0.1.0 共 20 tick x 1s；0.2.0 共 10 tick x 1s（更快的优化引擎，
//     进度条步进节奏也不同）；
//   * 输入校验：v2.0 在 doSimulation 前会校验 dbuu/仿真窗口是否配置完整；
//   * 所有日志/元数据统一带 "simlib v0.2.0" 前缀，info() 返回 (simlib, 0.2.0)。
// ============================================================================

static const SimLibInfo kInfo = {SIMLIB_NAME, SIMLIB_VERSION};

inline std::string logTag(){
    std::string tag = std::string("[") + SIMLIB_NAME + " v" + SIMLIB_VERSION + "] ";
    return tag;
}

// total ticks of the mock job (1 tick == 1 second)
static constexpr int kSimTotalTicks = 10;

// 0.2.0 模型默认工艺节点：7nm（比 0.1.0 的 14nm 更先进一代）
static const SimParams kDefaultParams = {
    7,              // node_nm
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
    // --- 0.2.0 mock optical model ---
    double aerialIntensity(const SimPoint& p) const;
    double blurRadiusUm() const;         // 7nm 光刻节点下的光学模糊半径(um)

    SimParams params_ = kDefaultParams;  // runtime-tunable model parameters
    double dbuu_ = 0.0;                  // design DBU (um per layout unit)
    LayoutPolysMap pattern_;             // configured layout pattern
    SimBox sim_box_{SimPoint(0.0, 0.0), SimPoint(0.0, 0.0)};  // configured sim box
    std::atomic<bool> cancel_{false};    // manual-interrupt flag
    std::atomic<int>  progress_{0};      // finished ticks (0..kSimTotalTicks)
};


// ---------------------------------------------------------------------------
//  Out-of-line method implementations


bool SimulationImpl::setDbuu(double dbuu)
{
    dbuu_ = dbuu;
    LOGI << logTag() << "set dbuu: " << dbuu_;
    return true;
}

bool SimulationImpl::setPattern(const LayoutPolysMap *pattern)
{
    if (!pattern) return false;
    pattern_ = *pattern;
    LOGI << logTag() << "set pattern (layers=" << pattern->size() << ")";
    return true;
}

bool SimulationImpl::setSimBox(const SimBox *sim_box)
{
    if (!sim_box) return false;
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
    // 0.2.0 特色：跑之前先校验关键输入（dbuu、仿真窗口）是否配置完整；
    // 未配置则直接失败，避免“空配置跑出结果”的假象（0.1.0 没有该校验）。
    const bool boxOk = sim_box_.min_corner().x() < sim_box_.max_corner().x() &&
                       sim_box_.min_corner().y() < sim_box_.max_corner().y();
    if (dbuu_ <= 0.0 || !boxOk)
    {
        LOGW << logTag() << "doSimulation skipped: incomplete config "
               << "(dbuu=" << dbuu_ << ", sim_box min=("
               << sim_box_.min_corner().x() << "," << sim_box_.min_corner().y()
               << "), max=(" << sim_box_.max_corner().x() << ","
               << sim_box_.max_corner().y() << "))";
        return false;
    }

    // reset any stale cancel from a previous run
    cancel_.store(false);

    LOGI << logTag() << "doSimulation start: node=" << params_.node_nm
            << "nm, dbuu=" << dbuu_ << ", sim_box min=("
            << sim_box_.min_corner().x() << "," << sim_box_.min_corner().y()
            << "), max=(" << sim_box_.max_corner().x() << ","
            << sim_box_.max_corner().y() << ")"
         << ", pattern layers=" << pattern_.size()
         << " (ticks=" << kSimTotalTicks << ")";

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


double SimulationImpl::blurRadiusUm() const
{
    // blur width in um, roughly proportional to the process node (v2 = 7nm)
    return (params_.node_nm > 0 ? params_.node_nm : 7.0) * 0.001 * 0.5;
}

double SimulationImpl::aerialIntensity(const SimPoint& p) const
{
    const double blur = blurRadiusUm();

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

SIM_EXTERN_C const SimLibInfo *sim_lib_info(void) { 
    return SimulationImpl::instance()->info(); 
}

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
