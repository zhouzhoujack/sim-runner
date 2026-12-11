#pragma once

#include <string>
#include <vector>
#include <utility>

#include "sim_engine.h"

class SimLibHandle;

class Simulator
{
public:
    Simulator(int id, SimLibHandle* lib_handle, SimConfig config);

    ~Simulator();

    bool start();

    bool set_dbuu(double dbuu);

    bool set_simBox(const SimBox& simBox);

    bool set_polys(const LayoutPolysMap& polys);

    // 运行时下发工艺参数（node/coef 等），透传到 SimEngine::configure → worker → sim lib
    bool setParams(const SimParams& params);

    bool getIntensity(const std::vector<double>& xVec, const std::vector<double>& yVec, std::vector<double>* rVec);

    bool getContourPolys(SimPolygons* polys);

    bool getSliceData(const std::vector<double>& pxVec, const std::vector<double>& pyVec,
                      std::vector<double>* ils, std::vector<bool>* statusVec);

    bool doSimulation();

    bool requestCancel();

    bool getProgress(int* cur, int* total);

    bool info(SimLibInfo* info) const;

    const SimConfig& config() const;

private:
    void release();

    int id_;  // simulator ID (0,1,2,...)
    SimLibHandle* lib_handle_;
    std::unique_ptr<SimEngine> engine_; 
    SimConfig config_;
};

