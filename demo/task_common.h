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


    static bool runSimWithProgress(const char* tag, Simulator* simulator, int cancelAfterMs = 0);

    static void makeSampleGrid(double x0, double x1, unsigned nx,
                               double y0, double y1, unsigned ny,
                               std::vector<double>* xs, std::vector<double>* ys);

    static void makeSampleLine(double x0, double x1, unsigned n, double y,std::vector<double>* xs, std::vector<double>* ys);

    static bool reportIntensity(const char* tag, Simulator* sim, const std::vector<double>& xs, const std::vector<double>& ys);
    static bool reportContours(const char* tag, Simulator* sim);
    static bool reportSlice(const char* tag, Simulator* sim, const std::vector<double>& xs, const std::vector<double>& ys);
};
