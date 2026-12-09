#pragma once

#include <initializer_list>
#include <string>
#include <vector>

#include "geo.h"
#include "simulator.h"

class SimLibManager;

// 带进度条运行 doSimulation（可选手动中断）：
// 在后台线程执行仿真，同时轮询 simlib 的进度并在终端绘制进度条。
// 若 cancelAfterMs > 0，则在运行该时长后自动发起手动中断（request_cancel）。
// 返回 doSimulation 的结果（true=正常完成，false=被中断/失败）。
bool runSimWithProgress(const char* tag, Simulator* simulator, int cancelAfterMs = 0);

// 由一组顶点构造一个闭合、方向规整的多边形（依次追加外环顶点并 correct）。
SimPolygon makePoly(std::initializer_list<SimPoint> pts);

// 注册并返回仿真库句柄（同名重复注册返回 nullptr）
SimLibHandle* loadSimLib(SimLibManager* mgr, const char* tag,
                         const std::string& verName, const std::string& libPath);

// 在已加载的仿真库上创建并启动一个 simulator（失败返回 nullptr）
Simulator* startSimulator(const char* tag, SimLibHandle* lib,
                          const SimConfig& config);

// 打印 worker 实际加载的仿真库版本（核对 dlopen 到的是 v1/v2 哪个版本）
bool logSimulatorInfo(const char* tag, Simulator* sim);

// 配置仿真公共输入：dbuu + 仿真窗口 + 版图层多边形
bool setupSimulator(const char* tag, Simulator* sim, double dbuu,
                    const SimBox& box, const LayoutPolysMap& polys);

// 在 [x0,x1] x [y0,y1] 内生成 nx*ny 等分的采样网格（含边界，(nx+1)*(ny+1) 个点）
void makeSampleGrid(double x0, double x1, unsigned nx,
                    double y0, double y1, unsigned ny,
                    std::vector<double>* xs, std::vector<double>* ys);

// 沿水平扫描线 y=const 在 [x0,x1] 上生成 n 等分采样点（含边界，n+1 个点）
void makeSampleLine(double x0, double x1, unsigned n, double y,
                    std::vector<double>* xs, std::vector<double>* ys);

// 拉取并打印三类仿真结果（intensity 统计 / contour 轮廓 / slice 扫描线）
bool reportIntensity(const char* tag, Simulator* sim,
                     const std::vector<double>& xs, const std::vector<double>& ys);
bool reportContours(const char* tag, Simulator* sim);
bool reportSlice(const char* tag, Simulator* sim,
                 const std::vector<double>& xs, const std::vector<double>& ys);
