#include "sim_worker.h"

#include <algorithm>
#include <dlfcn.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <thread>

#include "log_helper.h"
#include "simlib_utils.h"
#include "geo.h"

// ---------------------------------------------------------------------------
//  helper func


// ---------------------------------------------------------------------------
//  SimWorker

SimWorker::SimWorker(std::string name, std::string libPath, std::string respQueue)
    : name_(std::move(name)),
      libPath_(std::move(libPath)),
      respQueue_(std::move(respQueue))
{
    pid_ = getpid();
    cmdQueueName_ = cmdQueueName(name_);
    shmName_ = shmNameOf(name_);
}

SimWorker::~SimWorker()
{
    if (simThread_.joinable())
    {
        if (simRunning_.load() && cancelFn_)
            cancelFn_();
        simThread_.join();
    }

    if (handle_)
        dlclose(handle_);

    LOGD << logTag() << "~SimWorker() done";
}

std::string SimWorker::logTag() {
    std::ostringstream oss;
    oss << "(" << pid_ << ": " << name_ << ") ";
    return oss.str();
}

bool SimWorker::loadLibrary(std::string *err)
{
    void *h = dlopen(libPath_.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!h)
    {
        if (err)
        {
            *err = dlerror();
            LOGE << " dlopen failed: " << *err;
        }
        return false;
    }

    infoFn_ = reinterpret_cast<SimLibInfoFn>(dlsym(h, "sim_lib_info"));
    setDbuuFn_ = reinterpret_cast<SimLibSetDbuuFn>(dlsym(h, "set_dbuu"));
    setSimBoxFn_ = reinterpret_cast<SimLibSetSimBoxFn>(dlsym(h, "set_sim_box"));
    setParamsFn_ = reinterpret_cast<SimLibSetParamsFn>(dlsym(h, "set_sim_params"));
    doSimulationFn_ = reinterpret_cast<SimLibDoSimulationFn>(dlsym(h, "do_simulation"));
    setPatternFn_ = reinterpret_cast<SimLibSetPatternFn>(dlsym(h, "set_pattern"));
    getIntensityFn_ = reinterpret_cast<SimLibGetIntensityFn>(dlsym(h, "get_intensity"));
    getContourPolysFn_ = reinterpret_cast<SimLibGetContourPolysFn>(dlsym(h, "get_contour_polys"));
    getSliceDataFn_ = reinterpret_cast<SimLibGetSliceDataFn>(dlsym(h, "get_slice_data"));
    cancelFn_ = reinterpret_cast<SimLibCancelFn>(dlsym(h, "request_cancel"));
    getProgressFn_ = reinterpret_cast<SimLibGetProgressFn>(dlsym(h, "get_progress"));

    if (!infoFn_ || !setDbuuFn_)
    {
        if (err)
        {
            *err = "symbol resolution failed: missing sim api";
            LOGE << " dlopen failed: " << *err;
        }
        dlclose(h);
        return false;
    }

    handle_ = h;
    LOGI << logTag() << "Library loaded successfully";
    return true;
}

bool SimWorker::openQueues()
{
    resp_ = IpcMsgQueueHelper::openOrCreate(respQueue_, kQueueCount, kMaxMsgSize);
    cmd_ = IpcMsgQueueHelper::openOrCreate(cmdQueueName_, kQueueCount, kMaxMsgSize);
    shm_ = IpcShmHelper::openOrCreate(shmName_, maxShmSize());

    return resp_ && cmd_ && shm_;
}

void SimWorker::sendResult(const std::string &r)
{
    resp_->send(r);
}

bool SimWorker::sendContourPart(const std::string& msgId,
                                const std::map<std::string, std::string>& fields)
{
    if (!shm_ || !shm_->payloadCapacity() || msgId.empty())
        return false;
    const auto capacity = shm_->payloadCapacity();
    if (fields.at("func") == "get_contour_polys")
    {
        SimPolygons polys;
        if (!getContourPolysFn_ || !getContourPolysFn_(&polys))
            return false;
        contour_.bytes = encodePolygons(polys);
        if (contour_.bytes.size() > capacity)
        {
            // Never return a partial POLS payload to a legacy caller.
            if (!fields.count("chunks") || fields.at("chunks") != "1")
                return false;
            contour_.transfer = msgId;
        }
    }
    else
    {
        std::size_t offset = 0;
        if (contour_.transfer.empty() || !fields.count("transfer") ||
            fields.at("transfer") != contour_.transfer || !fields.count("offset") ||
            !pattern_transfer::parseSize(fields.at("offset"), offset) || offset != contour_.next)
            return false;
    }

    const auto total = contour_.bytes.size();
    const auto offset = contour_.next;
    if (offset >= total)
        return false;
    const auto count = std::min(capacity, total - offset);
    if (!shm_->write(contour_.bytes.substr(offset, count)))
        return false;

    std::vector<std::pair<std::string, std::string>> reply = {{"ok", "1"}};
    if (!contour_.transfer.empty())
    {
        reply.emplace_back("transfer", contour_.transfer);
        reply.emplace_back("offset", std::to_string(offset));
        reply.emplace_back("total", std::to_string(total));
    }
    contour_.next += count;
    if (contour_.next == total)
        contour_ = ContourReply{};
    sendResult(IpcMsgQueueHelper::build_msg("result", msgId, reply));
    return true;
}

bool SimWorker::handleCommand()
{
    LOGD << logTag() << "handleCommand run...";

    std::string buf;
    if(!cmd_->receive(&buf)){
        LOGI << logTag() << "can not receive message.";
        return true;
    }

    LOGD << logTag() << "receive message: " << buf;

    const auto m = IpcMsgQueueHelper::parse_msg(buf);
    const std::string cmd_type = m.count("evt") ? m.at("evt") : "";
    const std::string msg_id = m.count("id") ? m.at("id") : "";

    LOGD << logTag() << "command type:" << cmd_type << " id:" << msg_id;

    // Discard an abandoned snapshot on the next data operation. Progress
    // and cancel are control messages and do not own the shared slot.
    const auto funcIt = m.find("func");
    if (!contour_.bytes.empty() && cmd_type != "cancel" &&
        !(cmd_type == "query" && funcIt != m.end() &&
          (funcIt->second == "get_contour_chunk" || funcIt->second == "get_progress")))
        contour_ = ContourReply{};

    if (cmd_type == "cancel")
    {
        LOGI << logTag() << "manual cancel requested";
        if (cancelFn_) cancelFn_();
        return true;
    }
    if(cmd_type == "setting")
    {
        std::string func = m.at("func");

        if(func == "set_dbuu"){
            
            double dbuu = std::atof(m.at("dbuu").c_str());

            const bool ok = setDbuuFn_(dbuu);

            auto msg = IpcMsgQueueHelper::build_msg("result", msg_id, {
                {"ok", ok ? "1" : "0"}
            });

            sendResult(msg);
        }
        else if(func == "set_sim_box"){

            double x1=0.0, y1=0.0, x2=0.0, y2=0.0;
            if (setSimBoxFn_ &&std::sscanf(m.at("box").c_str(), "%lf,%lf,%lf,%lf", &x1, &y1, &x2, &y2) == 4)
            {
                const SimBox simBox(SimPoint(x1, y1), SimPoint(x2, y2));
                const bool ok = setSimBoxFn_(&simBox);

                auto msg = IpcMsgQueueHelper::build_msg("result", msg_id, {
                    {"ok", ok ? "1" : "0"}
                });

                sendResult(msg);
            }
            else
            {
                sendResult(IpcMsgQueueHelper::build_msg("result", msg_id, {{"ok", "0"}}));
            }
        }
        else if (func == "set_pattern" || func == "set_pattern_chunk")
        {
            bool complete = false;
            bool ok = false;
            auto commit = [&](const std::string& bytes) {
                LayoutPolysMap pattern;
                complete = true;
                return decodeLayoutPolys(bytes, &pattern) && setPatternFn_ && setPatternFn_(&pattern);
            };
            try
            {
                std::string part;
                if (shm_ && shm_->read(&part))
                {
                    if (func == "set_pattern")
                    {
                        patternReceiver_.reset();
                        ok = commit(part);
                    }
                    else
                    {
                        std::size_t offset = 0, total = 0;
                        ok = m.count("transfer") && m.count("offset") && m.count("total") &&
                             pattern_transfer::parseSize(m.at("offset"), offset) &&
                             pattern_transfer::parseSize(m.at("total"), total) &&
                             patternReceiver_.accept(m.at("transfer"), offset, total, part, commit);
                    }
                }
            }
            catch (const std::exception& e)
            {
                LOGE << "set_pattern failed: " << e.what();
                ok = false;
            }
            if (!ok) patternReceiver_.reset();
            sendResult(IpcMsgQueueHelper::build_msg("result", msg_id, {
                {"ok", ok ? "1" : "0"}, {"complete", complete ? "1" : "0"}
            }));
        }
        return true;     
    }
    else if (cmd_type == "query")
    {
        const std::string func = m.count("func") ? m.at("func") : "";

        if (func == "get_intensity")
        {
            // request: sample points via shm; response: intensity doubles via shm
            std::vector<SimPoint> pts;
            std::string payload;
            bool ok = false;
            if (shm_ && shm_->read(&payload) && decodePoints(payload, &pts) && getIntensityFn_)
            {
                std::vector<double> xVec, yVec, rVec;
                xVec.reserve(pts.size());
                yVec.reserve(pts.size());
                for (const SimPoint& p : pts) { 
                    xVec.push_back(p.x()); 
                    yVec.push_back(p.y()); 
                }

                ok = getIntensityFn_(xVec, yVec, &rVec);

                ok = ok && shm_ &&shm_->write(encodeDoubles(rVec));
            }
            sendResult(IpcMsgQueueHelper::build_msg("result", msg_id, {{"ok", ok ? "1" : "0"}}));
            return true;
        }
        else if (func == "get_contour_polys" || func == "get_contour_chunk")
        {
            if (!sendContourPart(msg_id, m))
            {
                contour_ = ContourReply{};
                sendResult(IpcMsgQueueHelper::build_msg("result", msg_id, {{"ok", "0"}}));
            }
            return true;
        }
        else if (func == "get_slice_data")
        {
            // request: slice points via shm; response: ils + status via shm
            std::vector<SimPoint> pts;
            std::string payload;
            bool ok = false;
            if (shm_ && shm_->read(&payload) && decodePoints(payload, &pts) && getSliceDataFn_)
            {
                std::vector<double> pxVec, pyVec, ils;
                std::vector<bool> status;
                pxVec.reserve(pts.size());
                pyVec.reserve(pts.size());
                for (const SimPoint& p : pts) 
                { 
                    pxVec.push_back(p.x()); 
                    pyVec.push_back(p.y()); 
                }

                ok = getSliceDataFn_(pxVec, pyVec, &ils, &status);
                ok = ok && shm_ && shm_->write(encodeSliceResult(ils, status));
            }
            sendResult(IpcMsgQueueHelper::build_msg("result", msg_id, {{"ok", ok ? "1" : "0"}}));
            return true;
        }

        else if (func == "get_progress")
        {
            // 进度查询：cur/total 通过消息字段直接返回（无需共享内存）
            int cur = 0, total = 0;
            const bool ok = getProgressFn_ && getProgressFn_(&cur, &total);
            auto msg = IpcMsgQueueHelper::build_msg("result", msg_id, {
                {"ok", ok ? "1" : "0"},
                {"cur", std::to_string(cur)},
                {"total", std::to_string(total)}
            });
            sendResult(msg);
            return true;
        }

        sendResult(IpcMsgQueueHelper::build_msg("result", msg_id, {{"ok", "0"}}));
        return true;
    }
    else if (cmd_type == "sim_func")
    {
        const std::string func = m.count("func") ? m.at("func") : "";
        if (func == "do_simulation")
        {
            if (!doSimulationFn_ || simRunning_.exchange(true))
            {
                // no lib support, or a simulation is already running
                sendResult(IpcMsgQueueHelper::build_msg("result", msg_id, {{"ok", "0"}}));
                return true;
            }

            // Run the (potentially long) simulation on a background thread so the
            // worker keeps listening and can honour a manual-cancel request.
            if (simThread_.joinable())
                simThread_.join();

            simThread_ = std::thread([this, msg_id]() {
                const bool ok = doSimulationFn_();

                simRunning_.store(false);

                auto msg = IpcMsgQueueHelper::build_msg("result", msg_id, {
                    {"ok", ok ? "1" : "0"},
                    {"canceled", ok ? "0" : "1"}
                });

                try
                {
                    sendResult(msg);
                }
                catch (const boost::interprocess::interprocess_exception& e)
                {
                    LOGE << logTag() << "failed to send simulation result: "<< e.what();
                    ::_exit(static_cast<int>(WorkerExitCode::Failure));
                }
            });
        }
    } 
    else if (cmd_type == "config")
    {
        // SimParams 通过共享内存传输（工艺参数下发），解码后交给 sim lib
        SimParams params;
        std::string payload;
        const bool got = shm_ && shm_->read(&payload) && decodeParams(payload, &params);
        const bool ok = got && setParamsFn_ && setParamsFn_(&params);
        sendResult(IpcMsgQueueHelper::build_msg("configured", msg_id, {{"ok", ok ? "1" : "0"}}));
        return true;
    }
    else if (cmd_type == "shutdown")
    {
        LOGI << logTag() << "run shutting down simulation worker command.";
        if (simThread_.joinable())
        {
            if (simRunning_.load() && cancelFn_)
                cancelFn_();
            simThread_.join();
        }
        resp_->send(IpcMsgQueueHelper::build_msg("bye", msg_id, {{"name", name_}}));
        return false;
    }
    
    return true;
}

WorkerExitCode SimWorker::run()
{
    std::string err;
    if (!loadLibrary(&err))
    {
        LOGE << logTag() << "failed to load simulation library: " << err;
        return WorkerExitCode::LoadLibFailed;
    }

    try
    {
        if (!openQueues())
        {
            LOGE << logTag() << " failed to open IPC queues";
            return WorkerExitCode::IpcInitFailed;
        }
    }
    catch (const boost::interprocess::interprocess_exception& e)
    {
        LOGE << logTag() << " failed to open IPC queues: " << e.what();
        return WorkerExitCode::IpcInitFailed;
    }
    catch (const std::exception& e)
    {
        LOGE << logTag() << " failed to open IPC queues: " << e.what();
        return WorkerExitCode::IpcInitFailed;
    }

    const SimLibInfo* info = infoFn_();
    std::string msg = IpcMsgQueueHelper::build_msg("hello", {
                                  {"name", name_},
                                  {"lib", libPath_},
                                  {"libname", info->name},
                                  {"version", info->version}});
    try
    {
        resp_->send(msg);
    }
    catch (const boost::interprocess::interprocess_exception& e)
    {
        LOGE << logTag() << " failed to send hello: " << e.what();
        return WorkerExitCode::IpcInitFailed;
    }
    catch (const std::exception& e)
    {
        LOGE << logTag() << " failed to send hello: " << e.what();
        return WorkerExitCode::IpcInitFailed;
    }

    LOGI << logTag() << "dlopen " << info->name << " v"<< info->version << " successfully.";

    try
    {
        while(true){
            bool flag = handleCommand();
            if(!flag){
                break;
            }
        }
    }
    catch (const boost::interprocess::interprocess_exception& e)
    {
        LOGE << logTag() << " command loop IPC error: " << e.what();
        return WorkerExitCode::Failure;
    }
    catch (const std::exception& e)
    {
        LOGE << logTag() << " command loop error: " << e.what();
        return WorkerExitCode::Failure;
    }

    return WorkerExitCode::Success;
}
