#include "task_common.h"

#include "simlib_manager.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include <boost/geometry.hpp>

#include "glog_helper.h"

bool runSimWithProgress(const char* tag, Simulator* simulator, int cancelAfterMs)
{
    if (!simulator)
        return false;

    std::atomic<bool> simDone{false};
    std::atomic<bool> simOk{false};
    std::thread simThread([&] {
        simOk.store(simulator->doSimulation());
        simDone.store(true);
    });

    // 轮询 simlib 进度并绘制进度条
    const int barWidth = 50;
    auto renderBar = [&](int pct, int cur, int total) {
        const int filled = barWidth * pct / 100;
        std::string bar(barWidth, '-');
        for (int i = 0; i < filled; ++i)
            bar[i] = '#';
        std::printf("\r[%s] progress [%s] %3d%% ", tag, bar.c_str(), pct);
        std::fflush(stdout);
    };

    // 可选：运行 cancelAfterMs 后自动发起手动中断
    const auto cancelAt = std::chrono::steady_clock::now()
                          + std::chrono::milliseconds(cancelAfterMs);
    bool canceledSent = false;

    int cur = 0, total = 1, lastPct = -1;
    while (!simDone.load())
    {
        if (cancelAfterMs > 0 && !canceledSent && std::chrono::steady_clock::now() >= cancelAt)
        {
            canceledSent = true;
            LOGI << "[" << tag << "] user manual interrupt -> request_cancel...";
            simulator->requestCancel();
        }

        int pct = 0;
        if (simulator->getProgress(&cur, &total) && total > 0)
            pct = static_cast<int>(100.0 * cur / total);
        if (pct > 100) pct = 100;
        if (pct != lastPct)
        {
            lastPct = pct;
            renderBar(pct, cur, total);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    simThread.join();

    // 结束后再查询一次最终进度，画到行尾并换行
    int fcur = cur, ftotal = total;
    simulator->getProgress(&fcur, &ftotal);

    int fpct = (ftotal > 0) ? static_cast<int>(100.0 * fcur / ftotal) : 0;

    if (fpct > 100) fpct = 100;
    renderBar(fpct, fcur, ftotal);

    std::printf("\n");
    std::fflush(stdout);

    return simOk.load();
}

SimPolygon makePoly(std::initializer_list<SimPoint> pts)
{
    SimPolygon poly;
    for (const SimPoint& p : pts)
        boost::geometry::append(poly, p);   // 依次追加外环顶点
    boost::geometry::correct(poly);         // 闭合环并规整顶点顺序
    return poly;
}

// ============================================================================
// task_0/task_1 共用的“加载并运行某个仿真库版本”公共函数
// ============================================================================

SimLibHandle* loadSimLib(SimLibManager* mgr, const char* tag,
                         const std::string& verName, const std::string& libPath)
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

Simulator* startSimulator(const char* tag, SimLibHandle* lib, const SimConfig& config)
{
    Simulator* sim = lib->addSimulator(config);
    if (!sim)
    {
        LOGE << "[" << tag << "] addSimulator failed";
        return nullptr;
    }

    // dlopen sim lib (通过 worker)
    if (!sim->start())
    {
        LOGE << "[" << tag << "] engine start failed";
        return nullptr;
    }
    return sim;
}

bool logSimulatorInfo(const char* tag, Simulator* sim)
{
    SimLibInfo info;
    if (!sim->info(&info))
    {
        LOGE << "[" << tag << "] query lib info failed";
        return false;
    }
    LOGI << "[" << tag << "] worker loaded: " << info.name << " v" << info.version;
    return true;
}

bool setupSimulator(const char* tag, Simulator* sim, double dbuu,
                    const SimBox& box, const LayoutPolysMap& polys)
{
    if (!sim->set_dbuu(dbuu))
    {
        LOGE << "[" << tag << "] set_dbuu failed: " << dbuu;
        return false;
    }
    if (!sim->set_simBox(box))
    {
        LOGE << "[" << tag << "] set_simBox failed";
        return false;
    }
    if (!sim->set_polys(polys))
    {
        LOGE << "[" << tag << "] set_polys failed (layers=" << polys.size() << ")";
        return false;
    }
    LOGI << "[" << tag << "] inputs ready: dbuu=" << dbuu
         << ", sim box=[" << box.min_corner().x() << "," << box.min_corner().y()
         << "]x[" << box.max_corner().x() << "," << box.max_corner().y()
         << "], layout layers=" << polys.size();
    return true;
}

void makeSampleGrid(double x0, double x1, unsigned nx,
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

void makeSampleLine(double x0, double x1, unsigned n, double y,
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

bool reportIntensity(const char* tag, Simulator* sim,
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

bool reportContours(const char* tag, Simulator* sim)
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

bool reportSlice(const char* tag, Simulator* sim,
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
        if (v > peak) peak = v;
    LOGI << "[" << tag << "] getSliceData ok: points=" << ils.size()
         << ", valid=" << okN << ", peak=" << peak;
    return true;
}
