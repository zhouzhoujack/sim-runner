#include "simulator.h"

#include "simlib_manager.h"

#include "log_helper.h"

// ---------------------------------------------------------------------------
//  Simulator Impl

Simulator::Simulator(int id, SimLibHandle* lib_handle, SimConfig config)
    : id_(id),
      lib_handle_(lib_handle),
      engine_(std::make_unique<SimEngine>(lib_handle_->name() + "_" + std::to_string(id_), lib_handle_->libPath())),
      config_(std::move(config))
{
    LOGI << "simulator created with ID: " << id_ << " lib: " << lib_handle_->name();
}

Simulator::~Simulator()
{
    LOGI << "simulator with ID: " << id_ << " is being destroyed.";
    release();
}

bool Simulator::start()
{
    return engine_ && engine_->start();
}

bool Simulator::setDbuu(double dbuu)
{
    return engine_->setDbuu(dbuu);
}

bool Simulator::setSimBox(const SimBox& simBox)
{
    return engine_->setSimBox(simBox);
}

bool Simulator::setPolys(const LayoutPolysMap& polys)
{
    return engine_->setPolys(polys);
}

bool Simulator::setParams(const SimParams& params)
{
    return engine_->configure(params);
}

bool Simulator::getIntensity(const std::vector<double>& xVec, const std::vector<double>& yVec, std::vector<double>* rVec)
{
    return engine_->getIntensity(xVec, yVec, rVec);
}

bool Simulator::getContourPolys(SimPolygons* polys)
{
    return engine_->getContourPolys(polys);
}

bool Simulator::getSliceData(const std::vector<double>& pxVec, const std::vector<double>& pyVec,
                             std::vector<double>* ils, std::vector<bool>* statusVec)
{
    return engine_->getSliceData(pxVec, pyVec, ils, statusVec);
}

bool Simulator::doSimulation()
{
    return engine_->doSimulation();
}

bool Simulator::requestCancel()
{
    return engine_->requestCancel();
}

bool Simulator::getProgress(int* cur, int* total)
{
    return engine_->getProgress(cur, total);
}

bool Simulator::info(SimLibInfo* info) const
{
    return engine_ && engine_->workerInfo(info);
}

const SimConfig& Simulator::config() const 
{ 
    return config_; 
}

int Simulator::id() const
{
    return id_;
}

void Simulator::release()
{
    if (engine_)
    {
        engine_->shutdown();  // stop the library worker
        engine_.reset();      // free the engine
    }
}
