#include "task_common.h"

#include "simlib_manager.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include <boost/geometry.hpp>

#include "log_helper.h"

// -------------------------------------------------------------------------
// Helper Func Implementation

namespace {

void renderProgressBar(const char* tag, int pct)
{
    constexpr int kBarWidth = 50;
    const int filled = kBarWidth * pct / 100;
    std::string bar(kBarWidth, '-');
    for (int i = 0; i < filled; ++i)
        bar[i] = '#';
    std::printf("\r[%s] progress [%s] %3d%% ", tag, bar.c_str(), pct);
    std::printf("\n");
    std::fflush(stdout);
}

} // namespace

// -------------------------------------------------------------------------
// TaskCommon Implementation

bool TaskCommon::runSimWithProgress(const char* tag, Simulator* simulator, int cancelAfterMs)
{
    if (!simulator)
        return false;

    std::atomic<bool> simDone{false};
    std::atomic<bool> simOk{false};

    std::thread simThread([&] {
        simOk.store(simulator->doSimulation());
        simDone.store(true);
    });


    // const auto cancelAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(cancelAfterMs);
    // bool canceledSent = false;

    int cur = 0, total = 1, lastPct = -1;
    while (!simDone.load())
    {
        // if (cancelAfterMs > 0 && !canceledSent && std::chrono::steady_clock::now() >= cancelAt)
        // {
        //     canceledSent = true;
        //     LOGI << "[" << tag << "] user manual interrupt -> request_cancel...";
        //     simulator->requestCancel();
        // }

        int pct = 0;
        if (simulator->getProgress(&cur, &total) && total > 0)
            pct = static_cast<int>(100.0 * cur / total);

        if (pct > 100) pct = 100;

        if (pct != lastPct)
        {
            lastPct = pct;
            renderProgressBar(tag, pct);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    simThread.join();

    // // 结束后再查询一次最终进度，画到行尾并换行
    // int fcur = cur, ftotal = total;
    // simulator->getProgress(&fcur, &ftotal);

    // int fpct = (ftotal > 0) ? static_cast<int>(100.0 * fcur / ftotal) : 0;

    // if (fpct > 100) 
    //     fpct = 100;

    // renderProgressBar(tag, fpct);

    // std::printf("\n");
    // std::fflush(stdout);

    return simOk.load();
}

SimLibHandle* TaskCommon::loadSimLib(SimLibManager* mgr, const char* tag, const std::string& verName, const std::string& libPath)
{
    SimLibHandle* lib = mgr->addSimLib(verName, libPath);
    if (!lib)
    {
        LOGE << "[" << tag << "] sim lib already registered: " << verName;
        return nullptr;
    }
    
    LOGI << "[" << tag << "] sim lib: " << verName << " -> " << libPath;
    return lib;
}

Simulator* TaskCommon::startSimulator(const char* tag, SimLibHandle* lib, const SimConfig& config)
{
    Simulator* sim = lib->addSimulator(config);
    if (!sim)
    {
        LOGE << "[" << tag << "] addSimulator failed";
        return nullptr;
    }

    // dlopen sim lib
    if (!sim->start())
    {
        LOGE << "[" << tag << "] engine start failed";
        return nullptr;
    }
    return sim;
}

void TaskCommon::makeSampleGrid(double x0, double x1, unsigned nx,
                                double y0, double y1, unsigned ny,
                                std::vector<double>* xs, std::vector<double>* ys)
{
    if (!xs || !ys || nx == 0 || ny == 0)
        return;

    xs->clear();
    ys->clear();

    for (unsigned i = 0; i <= nx; ++i)
    {
        const double x = x0 + (x1 - x0) * i / nx;
        for (unsigned j = 0; j <= ny; ++j)
        {
            xs->push_back(x);
            ys->push_back(y0 + (y1 - y0) * j / ny);
        }
    }
}

void TaskCommon::makeSampleLine(double x0, double x1, unsigned n, double y,
                                std::vector<double>* xs, std::vector<double>* ys)
{
    if (!xs || !ys || n == 0)
        return;
    xs->clear();
    ys->clear();

    for (unsigned k = 0; k <= n; ++k)
    {
        xs->push_back(x0 + (x1 - x0) * k / n);
        ys->push_back(y);
    }
}

bool TaskCommon::reportIntensity(const char* tag, Simulator* sim,
                                 const std::vector<double>& xs, const std::vector<double>& ys)
{
    std::vector<double> intensity;
    if (!sim->getIntensity(xs, ys, &intensity))
    {
        LOGE << "[" << tag << "] getIntensity failed";
        return false;
    }

    double iMin = 0.0, iMax = 0.0, iSum = 0.0;
    int aboveHalf = 0;

    if (!intensity.empty())
    {
        iMin = iMax = intensity[0];
    }

    for (double v : intensity)
    {
        if (v < iMin) iMin = v;
        if (v > iMax) iMax = v;
        iSum += v;
        if (v > 0.5) ++aboveHalf;
    }

    const double iMean = intensity.empty() ? 0.0 : iSum / intensity.size();

    LOGI << "[" << tag << "] getIntensity ok: samples=" << intensity.size()
         << ", min=" << iMin << ", max=" << iMax << ", mean=" << iMean
         << ", >0.5 count=" << aboveHalf;
    return true;
}

bool TaskCommon::reportContours(const char* tag, Simulator* sim)
{
    SimPolygons contours;
    if (!sim->getContourPolys(&contours))
    {
        LOGE << "[" << tag << "] getContourPolys failed";
        return false;
    }

    LOGI << "[" << tag << "] getContourPolys ok: contours=" << contours.size();
    for (size_t k = 0; k < contours.size() && k < 3; ++k)
    {
        LOGI << "[" << tag << "]   contour[" << k << "] verts=" << contours[k].outer().size()
             << ", area=" << boost::geometry::area(contours[k]);
    }
    return true;
}

bool TaskCommon::reportSlice(const char* tag, Simulator* sim,
                             const std::vector<double>& xs, const std::vector<double>& ys)
{
    std::vector<double> ils;
    std::vector<bool> status;
    if (!sim->getSliceData(xs, ys, &ils, &status))
    {
        LOGE << "[" << tag << "] getSliceData failed";
        return false;
    }

    int okN = 0;
    for (bool s : status)
        if (s) ++okN;

    double peak = 0.0;
    
    for (double v : ils)
        if (v > peak) 
            peak = v;
    
    LOGI << "[" << tag << "] getSliceData ok: points=" << ils.size()
         << ", valid=" << okN << ", peak=" << peak;
    return true;
}
