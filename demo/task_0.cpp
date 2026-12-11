#include "tasks.h"

#include "log_helper.h"


bool sim_task_0(const std::string& dir, SimLibManager* mgr)
{
    const char* tag = "task 0";
    LOGI << "[task 0]: run v1 simulation lib...";

    // 1) 加载并注册 v1.0 sim lib
    SimLibHandle* lib = loadSimLib(mgr, tag, "v1_sim_lib", dir + "/../sim-libs/libsimlib_v1.so");
    if (!lib)
        return false;

    // 2) 创建并启动 simulator（28nm 配置，仿真窗口 12 x 8 um）
    const SimBox box(SimPoint(0.0, 0.0), SimPoint(12.0, 8.0));
    SimConfig config{28, "inv_chain", {{0.0, 0.0}, {12.0, 0.0}, {12.0, 8.0}, {0.0, 8.0}}};
    Simulator* simulator = startSimulator(tag, lib, config);
    if (!simulator)
        return false;

    logSimulatorInfo(tag, simulator);

    // 3) 构造版图（v1 特有数据）
    LayoutPolysMap polys;

    SimPolygons& l1 = polys[1][0];
    l1.push_back(makePoly({{0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}}));
    l1.push_back(makePoly({{5.0, 1.0}, {6.0, 1.0}, {6.0, 4.0}, {5.0, 4.0}}));

    SimPolygons& l2 = polys[2][0];
    l2.push_back(makePoly({{1.0, 1.0}, {3.0, 1.0}, {3.0, 5.0}, {1.0, 5.0}}));

    SimPolygons& l3 = polys[3][1];
    l3.push_back(makePoly({{0.0, 2.0}, {1.5, 2.0}, {1.5, 3.0}, {0.0, 3.0}}));

    LOGI << "[task 0] layout polys ready: layers=" << polys.size()
         << ", total polys=" << (l1.size() + l2.size() + l3.size());

    // 4) 配置公共输入（dbuu / 仿真窗口 / 版图层多边形）
    if (!setupSimulator(tag, simulator, 1000.0, box, polys))
        return false;

    // 5) doSimulation：进度条展示执行流程
    const bool simOk = runSimWithProgress("task 0", simulator);
    LOGI << "[task 0] doSimulation ok=" << simOk << " (true => run to completion)";

    // 6) 拉取仿真结果（intensity / contour / slice，走公用函数）
    {
        std::vector<double> xs, ys;
        makeSampleGrid(0.0, 12.0, 24, 0.0, 8.0, 16, &xs, &ys);  // 0.5um 采样网格
        reportIntensity(tag, simulator, xs, ys);
    }

    reportContours(tag, simulator);

    {
        std::vector<double> xs, ys;
        makeSampleLine(0.0, 12.0, 48, 2.5, &xs, &ys);  // 沿 y=2.5 的水平扫描线
        reportSlice(tag, simulator, xs, ys);
    }

    // 7) doSimulation + 手动中断（与进度条统一入口）
    {
        // cancelAfterMs=200：运行约 200ms 后自动发起手动中断
        const bool simOk2 = runSimWithProgress("task 0", simulator, 200);
        LOGI << "[task 0] doSimulation ok=" << simOk2
             << " (false => aborted by manual interrupt)";
    }

    return true;
}
