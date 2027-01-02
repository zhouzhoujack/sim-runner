#pragma once

#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <thread>

#include "simlib_api.h"
#include "geo.h"
#include "ipc_msg_queue.h"
#include "ipc_shm.h"
#include "pattern_transfer.h"
#include "worker_exit_code.h"


using SimLibInfoFn      = const SimLibInfo* (*)();
using SimLibSetDbuuFn = bool (*)(double);
using SimLibSetSimBoxFn = bool (*)(const SimBox*);
using SimLibSetParamsFn = bool (*)(const SimParams*);
using SimLibDoSimulationFn = bool (*)();
using SimLibSetPatternFn = bool (*)(const LayoutPolysMap*);
using SimLibGetIntensityFn = bool (*)(const std::vector<double>&, const std::vector<double>&, std::vector<double>*);
using SimLibGetContourPolysFn = bool (*)(SimPolygons*);
using SimLibGetSliceDataFn = bool (*)(const std::vector<double>&, const std::vector<double>&, std::vector<double>*, std::vector<bool>*);
using SimLibCancelFn = void (*)();
using SimLibGetProgressFn = bool (*)(int*, int*);

class SimWorker
{
public:
    SimWorker(std::string name, std::string libPath, std::string respQueue);

    ~SimWorker(); 

    SimWorker(const SimWorker&) = delete;
    SimWorker& operator=(const SimWorker&) = delete;

    WorkerExitCode run();

private:
    std::string logTag();

    bool loadLibrary(std::string* err);  
    bool openQueues();                   
    bool sendContourPart(const std::string& msgId,
                         const std::map<std::string, std::string>& fields);
    bool handleCommand();               
    void sendResult(const std::string& r);  

    pid_t pid_;

    std::string name_;
    std::string libPath_;
    std::string respQueue_;
    std::string cmdQueueName_;
    std::string shmName_;

    void* handle_ = nullptr;

    // sim func api
    SimLibInfoFn  infoFn_ = nullptr;
    SimLibSetDbuuFn setDbuuFn_ = nullptr;
    SimLibSetSimBoxFn setSimBoxFn_ = nullptr;
    SimLibSetParamsFn setParamsFn_ = nullptr;
    SimLibDoSimulationFn doSimulationFn_ = nullptr;
    SimLibSetPatternFn setPatternFn_ = nullptr;
    SimLibGetIntensityFn getIntensityFn_ = nullptr;
    SimLibGetContourPolysFn getContourPolysFn_ = nullptr;
    SimLibGetSliceDataFn getSliceDataFn_ = nullptr;
    SimLibCancelFn cancelFn_ = nullptr;
    SimLibGetProgressFn getProgressFn_ = nullptr;

    // true while a long-running do_simulation is in flight (background thread)
    std::atomic<bool> simRunning_{false};
    std::thread simThread_;

    // One immutable POLS snapshot per serial contour query.
    struct ContourReply {
        std::string transfer;
        std::string bytes;
        std::size_t next = 0;
    } contour_;

    pattern_transfer::Receiver patternReceiver_;
    std::unique_ptr<IpcMsgQueue> resp_;  
    std::unique_ptr<IpcMsgQueue> cmd_;  
    std::unique_ptr<IpcShm> shm_;    
};
