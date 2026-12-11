#include "tasks.h"

#include "log_helper.h"


bool sim_task_1(const std::string& dir, SimLibManager* mgr)
{
    const char* tag = "task 1";
    LOGI << "[task 1]: run v2 simulation lib...";

    // 1) 加载并注册 v2.0 sim lib
    SimLibHandle* lib = loadSimLib(mgr, tag, "v2_sim_lib", dir + "/../sim-libs/libsimlib_v2.so");
    if (!lib)
        return false;

    // 2) 创建并启动 simulator（7nm 配置，仿真窗口 6 x 4 um）
    const SimBox box(SimPoint(0.0, 0.0), SimPoint(6.0, 4.0));
    SimConfig config{7, "inv_chain", {{0.0, 0.0}, {6.0, 0.0}, {6.0, 4.0}, {0.0, 4.0}}};
    Simulator* simulator = startSimulator(tag, lib, config);
    if (!simulator)
        return false;

    logSimulatorInfo(tag, simulator);

    // 3) 构造版图（v2 特有数据，7nm 小尺寸）
    LayoutPolysMap polys;

    SimPolygons& l1 = polys[1][0];
    l1.push_back(makePoly({{0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}}));
    l1.push_back(makePoly({{2.5, 0.5}, {3.0, 0.5}, {3.0, 2.0}, {2.5, 2.0}}));

    SimPolygons& l2 = polys[2][0];
    l2.push_back(makePoly({{0.5, 0.5}, {1.5, 0.5}, {1.5, 2.5}, {0.5, 2.5}}));

    SimPolygons& l3 = polys[3][1];
    l3.push_back(makePoly({{0.0, 1.0}, {0.75, 1.0}, {0.75, 1.5}, {0.0, 1.5}}));

    LOGI << "[task 1] layout polys ready: layers=" << polys.size()
         << ", total polys=" << (l1.size() + l2.size() + l3.size());

    // 4) 配置公共输入（dbuu / 仿真窗口 / 版图层多边形）
    if (!setupSimulator(tag, simulator, 1000.0, box, polys))
        return false;

    // 5) doSimulation：v2 为真实长任务模型（7nm，10 tick x 1s），进度条 + 可中断
    const bool simOk = runSimWithProgress("task 1", simulator);
    LOGI << "[task 1] doSimulation ok=" << simOk << " (true => run to completion)";

    // 6) 拉取仿真结果（v2 7nm 模型已实现，intensity / contour / slice 均有数据）
    {
        std::vector<double> xs, ys;
        makeSampleGrid(0.0, 6.0, 24, 0.0, 4.0, 16, &xs, &ys);  // 0.25um 采样网格
        reportIntensity(tag, simulator, xs, ys);
    }

    reportContours(tag, simulator);

    {
        std::vector<double> xs, ys;
        makeSampleLine(0.0, 6.0, 24, 2.0, &xs, &ys);  // 沿 y=2.0 的水平扫描线
        reportSlice(tag, simulator, xs, ys);
    }

    return true;
}
