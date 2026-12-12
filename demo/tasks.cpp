#include "tasks.h"

#include "log_helper.h"

bool sim_task_0(const std::string& dir, SimLibManager* mgr)
{
    const char* tag = "task 0";
    LOGI << "[task 0]: run v1 simulation lib...";

    // 1) 加载并注册 v1.0 sim lib
    SimLibHandle* lib = loadSimLib(mgr, tag, "simlib_0.1.0", dir + "/../sim-libs/0.1.0/lib/libsimlib.so.0.1.0");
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

bool sim_task_1(const std::string& dir, SimLibManager* mgr)
{
    const char* tag = "task 1";
    LOGI << "[task 1]: run v2 simulation lib...";

    // 1) 加载并注册 v2.0 sim lib
    SimLibHandle* lib = loadSimLib(mgr, tag, "simlib_0.2.0", dir + "/../sim-libs/0.2.0/lib/libsimlib.so.0.2.0");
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

// 场景：task_0 已经用默认工艺(14nm)跑过 v1 lib 的完整流程。本任务演示——
// 同一个 v1 .so（同一 handle，不重复加载），只改工艺参数(工艺节点)再跑仿真，
// 且能看到结果随工艺变化：
//   * 参数下发链路：simulator->setParams(SimParams) → engine->configure()
//     → worker(config) → sim_lib_set_params() → lib 内部 params_；
//   * doSimulation 日志里的 node 会变成下发的工艺节点，证明参数真的到了 lib；
// ============================================================================
bool sim_task_2(const std::string& dir, SimLibManager* mgr)
{
    const char* tag = "task 2";
    LOGI << "[task 2]: same v1 handle, different process node...";

    // 1) 复用 task_0 注册过的 v1 handle（同一 .so，不再 dlopen）
    SimLibHandle* lib = mgr->get("simlib_0.1.0");
    if (!lib)
        lib = loadSimLib(mgr, tag, "simlib_0.1.0", dir + "/../sim-libs/0.1.0/lib/libsimlib.so.0.1.0");
    if (!lib)
        return false;

    // 2) 在同一个 v1 handle 上新开一个 simulator
    const SimBox box(SimPoint(0.0, 0.0), SimPoint(12.0, 8.0));
    SimConfig config{250, "inv_chain", {{0.0, 0.0}, {12.0, 0.0}, {12.0, 8.0}, {0.0, 8.0}}};
    Simulator* simulator = startSimulator(tag, lib, config);
    if (!simulator)
        return false;

    logSimulatorInfo(tag, simulator);  // 应仍显示 simlib v1.0（同一 .so handle）

    // 3) 用与 task_0 相同的版图（12x8 窗口/3 层），便于对比
    LayoutPolysMap polys;

    SimPolygons& l1 = polys[1][0];
    l1.push_back(makePoly({{0.0, 0.0}, {2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}}));
    l1.push_back(makePoly({{5.0, 1.0}, {6.0, 1.0}, {6.0, 4.0}, {5.0, 4.0}}));

    SimPolygons& l2 = polys[2][0];
    l2.push_back(makePoly({{1.0, 1.0}, {3.0, 1.0}, {3.0, 5.0}, {1.0, 5.0}}));

    SimPolygons& l3 = polys[3][1];
    l3.push_back(makePoly({{0.0, 2.0}, {1.5, 2.0}, {1.5, 3.0}, {0.0, 3.0}}));

    LOGI << "[task 2] layout polys ready: layers=" << polys.size()
         << ", total polys=" << (l1.size() + l2.size() + l3.size());

    if (!setupSimulator(tag, simulator, 1000.0, box, polys))
        return false;

    // 4) 下发“不同工艺参数”：老工艺 0.25um(250nm)，其余字段保持默认
    SimParams legacyParams;
    legacyParams.node_nm = 250;
    if (!simulator->setParams(legacyParams))
    {
        LOGE << "[task 2] setParams(node=250) failed";
        return false;
    }

    // 5) 用该工艺跑一次完整仿真（lib 日志应出现 node=250nm）
    const bool simOk = runSimWithProgress(tag, simulator);
    LOGI << "[task 2] doSimulation ok=" << simOk
         << " (legacy 250nm node run)";

    // 6) 对比同一版图下两个工艺节点的成像（采样点偏移半格 0.25um，落在
    //    图形边缘外侧的“过渡带”，节点差异才在统计里可见）
    std::vector<double> xs, ys;
    makeSampleGrid(0.125, 11.875, 47, 0.125, 7.875, 31, &xs, &ys);  // 0.25um 偏移网格

    LOGI << "[task 2] intensity @ node=250nm (legacy):";
    reportIntensity(tag, simulator, xs, ys);

    {
        SimParams advParams;  // 默认 node=14nm（先进工艺）
        if (simulator->setParams(advParams))
        {
            LOGI << "[task 2] intensity @ node=14nm (default):";
            reportIntensity(tag, simulator, xs, ys);
        }
    }

    // 7) 顺手拉一次 slice 扫描线（y=2.5），展示该工艺下的成像剖面
    {
        std::vector<double> lx, ly;
        makeSampleLine(0.0, 12.0, 48, 2.5, &lx, &ly);
        reportSlice(tag, simulator, lx, ly);
    }

    return true;
}