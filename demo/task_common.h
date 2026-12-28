#pragma once

#include <initializer_list>
#include <string>
#include <vector>

#include "geo.h"
#include "simulator.h"

class SimLibManager;


class TaskCommon
{
public:
    TaskCommon() = delete;

    static SimLibHandle* loadSimLib(SimLibManager* mgr, const char* tag, const std::string& verName, const std::string& libPath);

    static Simulator* startSimulator(const char* tag, SimLibHandle* lib, const SimConfig& config);


    // 带进度条运行 doSimulation（可选手动中断）：
    // 在后台线程执行仿真，同时轮询 simlib 的进度并在终端绘制进度条。
    // 若 cancelAfterMs > 0，则在运行该时长后自动发起手动中断（request_cancel）。
    // 返回 doSimulation 的结果（true=正常完成，false=被中断/失败）。
    static bool runSimWithProgress(const char* tag, Simulator* simulator, int cancelAfterMs = 0);

    static void makeSampleGrid(double x0, double x1, unsigned nx,
                               double y0, double y1, unsigned ny,
                               std::vector<double>* xs, std::vector<double>* ys);

    static void makeSampleLine(double x0, double x1, unsigned n, double y,std::vector<double>* xs, std::vector<double>* ys);

    static bool reportIntensity(const char* tag, Simulator* sim, const std::vector<double>& xs, const std::vector<double>& ys);
    static bool reportContours(const char* tag, Simulator* sim);
    static bool reportSlice(const char* tag, Simulator* sim, const std::vector<double>& xs, const std::vector<double>& ys);
};
