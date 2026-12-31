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

    bool setDbuu(double dbuu);

    bool setSimBox(const SimBox& simBox);

    bool setPolys(const LayoutPolysMap& polys);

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

    int id() const;

private:
    void release();

    int id_; 
    SimLibHandle* lib_handle_;
    std::unique_ptr<SimEngine> engine_; 
    SimConfig config_;
};

