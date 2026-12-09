#pragma once

#include <memory>
#include <string>
#include <vector>

#include "simlib_utils.h"
#include "utils.h"

class SimEngine
{
public:
    SimEngine(std::string name, std::string libPath);

    ~SimEngine();

    bool start();

    bool set_dbuu(double dbuu);

    bool set_simBox(const SimBox& simBox);

    bool set_polys(const LayoutPolysMap& polys);

    bool getIntensity(const std::vector<double>& xVec, const std::vector<double>& yVec, std::vector<double>* rVec);

    bool getContourPolys(SimPolygons* polys);

    bool getSliceData(const std::vector<double>& pxVec, const std::vector<double>& pyVec,
                      std::vector<double>* ils, std::vector<bool>* statusVec);

    bool doSimulation();

    bool requestCancel();

    bool getProgress(int* cur, int* total);

    bool configure(const SimParams& params);

    bool workerInfo(SimLibInfo* info) const;

    void shutdown();

private:
    SimEngine(const SimEngine&) = delete;
    SimEngine& operator=(const SimEngine&) = delete;

    struct SimEngineImpl; 
    std::unique_ptr<SimEngineImpl> impl_; 
};
