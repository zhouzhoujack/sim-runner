#include "sim_engine.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <exception>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "log_helper.h"
#include "ipc_msg_queue.h"
#include "ipc_shm.h"
#include "pattern_transfer.h"
#include "simlib_utils.h"
#include "worker_exit_code.h"

// ------------------------------------------------
//  helper func

struct Worker
{
    std::string name;
    pid_t pid = -1;
    std::string lib;      // currently loaded library path
    std::string libname;  // library name
    std::string version;  // current version
};

bool workerDebugWaitEnabled()
{
    const char* v = std::getenv("SIM_WORKER_WAIT_DEBUG");
    return v && v[0] != '\0' && std::string(v) != "0";
}

pid_t createWorker(const std::string& exe, const std::string& name, const std::string& lib, const std::string& respQueue)
{
    const pid_t pid = fork();
    if (pid < 0)
    {
        const int err = errno;
        LOGE << "fork failed, errno: " << err<< ", reason: " << std::strerror(err);
        return -1;
    }

    if (pid == 0)
    {
        LOGI << "create sim worker: " << exe;
        execl(exe.c_str(), "sim_worker", name.c_str(), lib.c_str(), respQueue.c_str(), static_cast<char*>(nullptr));
        _exit(static_cast<int>(WorkerExitCode::ExecFailed));
    }

    return pid;
}

// ------------------------------------------------
//  SimEngineImpl implementation

struct SimEngine::SimEngineImpl
{
    SimEngineImpl(std::string name, std::string libPath)
    {
        worker.name = name;
        worker.lib = libPath;

        resQueueName_ = resQueueName(worker.name);
        cmdQueueName_ = cmdQueueName(worker.name);
        shmName_ = shmNameOf(worker.name);
        
        LOGI << "res queue name: " << resQueueName_;
        LOGI << "cmd queue name: " << cmdQueueName_;
        LOGI << "shm name: " << shmName_;
        LOGI << "created for worker: " << name ;
    }

    ~SimEngineImpl() { 
        cleanup(); 
    }

    void sendCmd(const std::string& msg)
    {
        if (cmdMq)
            cmdMq->send(msg);
    }

    std::string sendCmdWithId(const std::string& evt, const std::vector<std::pair<std::string, std::string>>& kv = {})
    {
        std::lock_guard<std::mutex> lock(respMutex);

        // 检测 Worker 是否存活
        if (reapWorker(WNOHANG) != ChildState::Running)
        {
            LOGE << "worker is not running";
            started.store(false);
            return {};
        }

        const std::string msgId = IpcMsgQueueHelper::next_msg_id();
        const std::string msg = IpcMsgQueueHelper::build_msg(evt, msgId, kv);

        try
        {
            if (!cmdMq || !cmdMq->trySend(msg))
                return {};
        }
        catch (const boost::interprocess::interprocess_exception& e)
        {
            LOGE << "IPC send failed: " << e.what();
            return {};
        }

        return msgId;
    }

    bool recvMatching(const std::string& evt, std::map<std::string, std::string>* out, const std::string& msgId = "",
                      int timeoutMs = 3000)
    {
        bool handshake = (evt == "hello");

        auto matches = [&](const std::map<std::string, std::string>& m) {
            const bool evtMatches = m.count("evt") && m.at("evt") == evt;
            const bool idMatches = handshake || (m.count("id") && m.at("id") == msgId);
            return evtMatches && idMatches;
        };

        if (!handshake && msgId.empty())
        {
            LOGE << "invalid message id";
            return false;
        }

        using namespace std::chrono;
        const auto deadline = steady_clock::now() + milliseconds(timeoutMs);
        const auto healthCheck = milliseconds(20);
        std::unique_lock<std::mutex> lock(respMutex);
        while (true)
        {
            if ((!handshake && !started) || !workerAliveLocked())
                return false;

            auto it = std::find_if(pendingMsgs.begin(), pendingMsgs.end(), matches);
            if (it != pendingMsgs.end())
            {
                if (out) *out = std::move(*it);
                pendingMsgs.erase(it);
                return true;
            }

            const auto now = steady_clock::now();
            if (now >= deadline)
                return false;

            // One queue reader per engine. Other callers wait for their cached
            // reply or for the reader to hand over the queue.
            if (receiving)
            {
                respChanged.wait_until(lock, deadline);
                continue;
            }

            // A reply wakes the reader immediately. The slice only limits
            // how long an idle queue can delay the next worker liveness check.
            const auto remaining = duration_cast<milliseconds>(deadline - now);
            const auto waitMs = std::max(milliseconds(1), std::min(remaining, healthCheck));
            std::string msg;
            receiving = true;
            lock.unlock();  // allow progress queries and cancellation
            try
            {
                const bool received = resp->timedReceive(&msg, static_cast<int>(waitMs.count()));
                lock.lock();
                receiving = false;
                respChanged.notify_all();
                if (!received)
                    continue;

                auto m = IpcMsgQueueHelper::parse_msg(msg);
                if (matches(m))
                {
                    if (out) *out = std::move(m);
                    return true;
                }
                pendingMsgs.push_back(std::move(m));
            }
            catch (const std::exception& e)
            {
                if (!lock.owns_lock())
                {
                    lock.lock();
                    receiving = false;
                    respChanged.notify_all();
                }
                LOGE << "IPC receive failed: " << e.what();
                return false;
            }
        }
    }

    // After a successful send, only a matching reply releases the SHM slot.
    // A negative reply is still a reply. A failed send never handed it off.
    bool recvShmReply(const std::string& event, std::map<std::string, std::string>* reply,
                      const std::string& msgId, int timeoutMs, const char* operation)
    {
        if (msgId.empty())
        {
            LOGE << worker.name << " " << operation << " send failed";
            return false;
        }
        if (recvMatching(event, reply, msgId, timeoutMs))
            return true;

        // The worker may still read or overwrite the slot after our deadline.
        started.store(false);
        LOGE << worker.name << " " << operation << " missing reply, id=" << msgId
             << ", shutdown and restart required";
        return false;
    }

    enum class ChildState { Running, Gone, Error };

    ChildState reapWorker(int options)
    {
        const pid_t pid = worker.pid;
        if (pid <= 0)
            return ChildState::Gone;

        int status = 0;
        pid_t rc;
        do {
            rc = ::waitpid(pid, &status, options);
        } while (rc == -1 && errno == EINTR);

        if (rc == 0)
        {
            LOGD << "worker pid=" << pid << " still running";
            return ChildState::Running;
        }

        if (rc == -1)
        {
            const int err = errno;
            if (err != ECHILD)
            {
                LOGE << "waitpid failed, pid=" << pid << " errno=" << err;
                return ChildState::Error;
            }
            // No longer our child. Never signal this PID again.
            LOGW << "worker already reaped, pid=" << pid;
        }
        else if (WIFSIGNALED(status))
        {
            LOGW << "worker pid=" << pid << " terminated by signal " << WTERMSIG(status);
        }
        else if (WIFEXITED(status))
        {
            LOGI << "worker pid=" << pid << " exit code=" << WEXITSTATUS(status);
        }
        else{
            LOGW << "worker pid=" << pid << " unknown status";
            return ChildState::Running;
        }

        worker.pid = -1;
        return ChildState::Gone;
    }

    ChildState waitForWorker(int timeoutMs)
    {
        using namespace std::chrono;
        const auto deadline = steady_clock::now() + milliseconds(timeoutMs);
        while (true)
        {
            const auto state = reapWorker(WNOHANG);
            if (state != ChildState::Running || steady_clock::now() >= deadline)
                return state;
            ::usleep(20000);
        }
    }

    void stopWorker()
    {
        if (reapWorker(WNOHANG) != ChildState::Running)
            return ;

        // A crashed worker cannot acknowledge shutdown. Even a "bye"
        // would not guarantee the worker finished its destructors.
        bool sent = false;
        try
        {
            sent = cmdMq && cmdMq->trySend(IpcMsgQueueHelper::build_msg("shutdown"));
        }
        catch (const std::exception& e)
        {
            LOGW << "cannot send shutdown: " << e.what();
        }

        if (sent && waitForWorker(10000) != ChildState::Running)
            return;

        if (::kill(worker.pid, SIGTERM) == -1 && errno != ESRCH)
        {
            LOGE << "SIGTERM failed for pid=" << worker.pid << " errno=" << errno;
        }
        if (waitForWorker(1000) != ChildState::Running)
            return;

        if (::kill(worker.pid, SIGKILL) == -1 && errno != ESRCH)
        {
            LOGE << "SIGKILL failed for pid=" << worker.pid << " errno=" << errno;
            reapWorker(WNOHANG);
            return;
        }

        while (reapWorker(0) == ChildState::Running) {

        }
    }

    void cleanup()
    {
        started = false;

        if (worker.pid <= 0 && !cmdMq && !resp && !shm)
            return;

        stopWorker();

        pendingMsgs.clear();
        cmdMq.reset();
        resp.reset();
        shm.reset();

        IpcMsgQueueHelper::remove(cmdQueueName_);
        IpcShmHelper::remove(shmName_);
        IpcMsgQueueHelper::remove(resQueueName_);
    }

    bool workerAliveLocked()
    {
        const auto state = reapWorker(WNOHANG);

        if (state == ChildState::Running)
            return true;

        started.store(false);

        if (state == ChildState::Gone)
        {
            LOGE << worker.name<< " worker exited unexpectedly";
        }

        return false;
    }

    Worker worker;  
    std::atomic<bool> started{false};

    std::string resQueueName_;
    std::string cmdQueueName_;
    std::string shmName_;

    std::unique_ptr<IpcMsgQueue> cmdMq;
    std::unique_ptr<IpcMsgQueue> resp;  
    std::unique_ptr<IpcShm> shm;

    std::mutex respMutex;
    std::mutex shmMutex;
    std::condition_variable respChanged;
    bool receiving = false;
    std::vector<std::map<std::string, std::string>> pendingMsgs;
};

// ------------------------------------------------
//  SimEngine implementation

SimEngine::SimEngine(std::string name, std::string libPath)
    : impl_(std::make_unique<SimEngineImpl>(name, libPath))
{

}

SimEngine::~SimEngine() 
{ 
    shutdown(); 
    LOGD << "~SimEngine() done";
}

bool SimEngine::start()
{
    if (impl_->started)
    {
        if (impl_->reapWorker(WNOHANG) == SimEngineImpl::ChildState::Running)
            return true;
        impl_->cleanup();
    }

    if (impl_->worker.pid > 0)
    {
        LOGE << "previous worker has not been reaped";
        return false;
    }

    // Clean up possibly leftover IPC queues / shared memory
    IpcMsgQueueHelper::remove(impl_->resQueueName_);
    IpcMsgQueueHelper::remove(impl_->cmdQueueName_);
    IpcShmHelper::remove(impl_->shmName_);

    try
    {
        impl_->resp = IpcMsgQueueHelper::openOrCreate(impl_->resQueueName_, kQueueCount, kMaxMsgSize);
        impl_->cmdMq = IpcMsgQueueHelper::openOrCreate(impl_->cmdQueueName_, kQueueCount, kMaxMsgSize);
        impl_->shm = IpcShmHelper::openOrCreate(impl_->shmName_, maxShmSize());
    }
    catch (const boost::interprocess::interprocess_exception& e)
    {
        LOGE << "IPC initialization failed: " << e.what();

        impl_->cleanup();
        return false;
    }

    const std::string workerExe = appDir() + "/sim_worker";
    Worker& w = impl_->worker;
    w.pid = createWorker(workerExe, w.name, w.lib, impl_->resQueueName_);
    if (w.pid < 0)
    {
        LOGE << "fork failed, errno=" << errno;
        impl_->cleanup();
        return false;
    }
    LOGI << "created worker: " << w.name << " pid: " << w.pid;

    // SIM_WORKER_WAIT_DEBUG 下 worker 会等待调试器附加，放宽 hello 超时
    const bool waitDebug = workerDebugWaitEnabled();
    if (waitDebug)
        LOGI << "worker debug wait enabled, attach with: gdb -p " << w.pid;
    const int helloTimeoutMs = waitDebug ? 30 * 60 * 1000 : 20 * 1000;

    // Wait for the worker to report hello
    std::map<std::string, std::string> hello;
    if (!impl_->recvMatching("hello", &hello, "", helloTimeoutMs))
    {
        LOGE << "timeout waiting for worker hello";
        impl_->cleanup();
        return false;
    }

    if (!hello.count("name") || hello.at("name") != w.name)
    {
        LOGE << "unexpected worker hello";

        impl_->cleanup();
        return false;
    }


    w.lib = hello["lib"];
    w.libname = hello["libname"];
    w.version = hello["version"];
    LOGI << "worker: " << w.name << " ready for sim lib: " << w.libname << " v" << w.version ;
    impl_->started = true;

    return true;
}

bool SimEngine::configure(const SimParams& params)
{
    if (!impl_->started)
    {
        LOGW << "engine not started";
        return false;
    }
    static int tag = 0;
    const int t = ++tag;
    const std::string& worker = impl_->worker.name;

    // SimParams travel through the shared-memory region; the queue message
    // only carries the control fields + the shm name.
    const std::string payload = encodeParams(params);
    std::lock_guard<std::mutex> lock(impl_->shmMutex);
    if (!impl_->shm->write(payload))
    {
        LOGE << worker << " write params payload to shm failed";
        return false;
    }
    const std::string msgId = impl_->sendCmdWithId("config", {{"tag", num(t)},
                                                     {"shm", impl_->shmName_}});
    std::map<std::string, std::string> r;
    if (!impl_->recvShmReply("configured", &r, msgId, 30000, "configure"))
        return false;
    return r["ok"] == "1";
}

bool SimEngine::workerInfo(SimLibInfo* info) const
{
    const Worker& w = impl_->worker;
    if (info)
    {
        info->name = w.libname;
        info->version = w.version;
    }
    return true;
}

bool SimEngine::setDbuu(double dbuu)
{
    if (!impl_->started)
    {
        LOGW << "engine not started";
        return false;
    }

    const std::string msgId = impl_->sendCmdWithId("setting", {
        {"func", "set_dbuu"},
        {"dbuu", std::to_string(dbuu)}
    });

    std::map<std::string, std::string> r;
    if (!impl_->recvMatching("result", &r, msgId))
    {
        LOGE << impl_->worker.name << " setDbuu timeout";
        return false;
    }

    return r["ok"] == "1";
}

bool SimEngine::requestCancel()
{
    if (!impl_->started)
    {
        LOGW << "engine not started";
        return false;
    }

    if (impl_->sendCmdWithId("cancel").empty())
        return false;

    LOGI << "manual cancel requested for worker: "
         << impl_->worker.name;

    return true;
}

bool SimEngine::getProgress(int* cur, int* total)
{
    if (!impl_->started || !cur || !total)
    {
        LOGW << "engine not started or null output";
        return false;
    }

    const std::string msgId = impl_->sendCmdWithId("query", {
        {"func", "get_progress"},
        {"shm", impl_->shmName_}
    });

    std::map<std::string, std::string> r;
    if (!impl_->recvMatching("result", &r, msgId))
    {
        LOGE << impl_->worker.name << " get_progress timeout";
        return false;
    }
    if (r["ok"] != "1") return false;

    *cur = std::atoi(r.count("cur") ? r["cur"].c_str() : "0");
    *total = std::atoi(r.count("total") ? r["total"].c_str() : "0");
    return true;
}

bool SimEngine::setSimBox(const SimBox& simBox)
{
    if (!impl_->started)
    {
        LOGW << "engine not started";
        return false;
    }

    // SimBox (min/max corners) travels in the queue message as "minx,miny,maxx,maxy".
    char box[128];
    std::snprintf(box, sizeof(box), "%.3f,%.3f,%.3f,%.3f",
                  simBox.min_corner().x(), simBox.min_corner().y(),
                  simBox.max_corner().x(), simBox.max_corner().y());

    const std::string msgId = impl_->sendCmdWithId("setting", {
        {"func", "set_sim_box"},
        {"box", box}
    });

    std::map<std::string, std::string> r;
    if (!impl_->recvMatching("result", &r, msgId, 3000))
    {
        LOGE << impl_->worker.name << " set_sim_box timeout";
        return false;
    }

    return r["ok"] == "1";
}

bool SimEngine::setPolys(const LayoutPolysMap& polys)
{
    if (!impl_->started)
    {
        LOGW << "engine not started";
        return false;
    }

    // setPolys is a serial configuration operation. Never overwrite the
    // shared slot before the Worker acknowledges this particular part.
    const std::string payload = encodeLayoutPolys(polys);
    std::lock_guard<std::mutex> lock(impl_->shmMutex);
    const auto capacity = impl_->shm->payloadCapacity();
    const bool chunked = payload.size() > capacity;
    const std::string transfer = chunked ? IpcMsgQueueHelper::next_msg_id() : "";
    if (capacity == 0) return false;

    auto send = [&](std::size_t offset, const std::string& part) {
        if (!impl_->shm->write(part))
        {
            LOGE << "setPolys write failed at " << offset << "/" << payload.size();
            return false;
        }
        std::vector<std::pair<std::string, std::string>> fields = {
            {"func", chunked ? "set_pattern_chunk" : "set_pattern"},
            {"shm", impl_->shmName_}
        };
        if (chunked)
        {
            fields.emplace_back("transfer", transfer);
            fields.emplace_back("offset", std::to_string(offset));
            fields.emplace_back("total", std::to_string(payload.size()));
        }
        const auto msgId = impl_->sendCmdWithId("setting", fields);
        std::map<std::string, std::string> result;
        const bool finalPart = part.size() == payload.size() - offset;
        if (!impl_->recvShmReply("result", &result, msgId, chunked && finalPart ? 30000 : 3000, "setPolys"))
        {
            LOGE << "setPolys failed at " << offset << "/" << payload.size();
            return false;
        }
        if (result["ok"] != "1" ||
            (chunked && result["complete"] != (finalPart ? "1" : "0")))
        {
            LOGE << "setPolys rejected at " << offset << "/" << payload.size();
            return false;
        }
        return true;
    };

    if (!chunked) return send(0, payload);
    return pattern_transfer::sendChunks(payload, capacity, send);
}

bool SimEngine::getIntensity(const std::vector<double>& xVec, const std::vector<double>& yVec, std::vector<double>* rVec)
{
    if (!impl_->started || !rVec)
    {
        LOGW << "engine not started or null result";
        return false;
    }

    if (xVec.size() != yVec.size())
    {
        LOGE << impl_->worker.name << " mismatched intensity coordinates";
        return false;
    }

    const size_t n = xVec.size();
    std::vector<SimPoint> pts;
    pts.reserve(n);
    for (size_t i = 0; i < n; ++i)
        pts.emplace_back(xVec[i], yVec[i]);

    std::lock_guard<std::mutex> lock(impl_->shmMutex);
    if (!impl_->shm->write(encodePoints(pts)))
    {
        LOGE << impl_->worker.name << " write query payload to shm failed";
        return false;
    }
    const std::string msgId = impl_->sendCmdWithId("query", {
        {"func", "get_intensity"},
        {"shm", impl_->shmName_}
    });

    std::map<std::string, std::string> r;
    if (!impl_->recvShmReply("result", &r, msgId, 30000, "get_intensity"))
        return false;
    if (r["ok"] != "1") return false;

    std::string payload;
    if (!impl_->shm->read(&payload)) return false;
    return decodeDoubles(payload, rVec);
}

bool SimEngine::getContourPolys(SimPolygons* polys)
{
    if (!impl_->started || !polys)
    {
        LOGW << "engine not started or null result";
        return false;
    }

    // Like setPolys, this call owns the shared slot until it returns.
    std::lock_guard<std::mutex> lock(impl_->shmMutex);
    const auto capacity = impl_->shm->payloadCapacity();
    const auto transfer = impl_->sendCmdWithId("query", {
        {"func", "get_contour_polys"}, {"chunks", "1"}, {"shm", impl_->shmName_}
    });
    auto msgId = transfer;
    pattern_transfer::Receiver receiver;
    std::size_t offset = 0;
    auto commit = [polys](const std::string& bytes) {
        SimPolygons decoded;
        if (!decodePolygons(bytes, &decoded))
            return false;
        polys->swap(decoded);
        return true;
    };

    while (!msgId.empty())
    {
        std::map<std::string, std::string> r;
        if (!impl_->recvShmReply("result", &r, msgId, offset == 0 ? 30000 : 3000, "getContourPolys"))
        {
            LOGE << "contour failed at " << offset;
            return false;
        }
        std::string part;
        if (r["ok"] != "1" || !impl_->shm->read(&part))
            return false;

        // Single-slot results retain the original response format.
        if (!offset && !r.count("transfer") && !r.count("offset") && !r.count("total"))
            return commit(part);

        std::size_t receivedOffset = 0, total = 0;
        if (r["transfer"] != transfer ||
            !pattern_transfer::parseSize(r["offset"], receivedOffset) || receivedOffset != offset ||
            !pattern_transfer::parseSize(r["total"], total) || total <= capacity || offset >= total ||
            part.size() != std::min(capacity, total - offset) ||
            !receiver.accept(transfer, offset, total, part, commit))
            return false;

        offset += part.size();
        if (offset == total)
            return true;

        // The next pull acknowledges that the previous slot was copied.
        msgId = impl_->sendCmdWithId("query", {
            {"func", "get_contour_chunk"}, {"transfer", transfer}, {"offset", std::to_string(offset)}
        });
    }
    return false;
}

bool SimEngine::getSliceData(const std::vector<double>& pxVec, const std::vector<double>& pyVec,
                             std::vector<double>* ils, std::vector<bool>* statusVec)
{
    if (!impl_->started || !ils || !statusVec)
    {
        LOGW << "engine not started or null result";
        return false;
    }

    if (pxVec.size() != pyVec.size())
    {
        LOGE << impl_->worker.name << " mismatched slice coordinates";
        return false;
    }

    const size_t n = pxVec.size();
    std::vector<SimPoint> pts;
    pts.reserve(n);
    for (size_t i = 0; i < n; ++i)
        pts.emplace_back(pxVec[i], pyVec[i]);

    std::lock_guard<std::mutex> lock(impl_->shmMutex);
    if (!impl_->shm->write(encodePoints(pts)))
    {
        LOGE << impl_->worker.name << " write query payload to shm failed";
        return false;
    }
    const std::string msgId = impl_->sendCmdWithId("query", {
        {"func", "get_slice_data"},
        {"shm", impl_->shmName_}
    });

    std::map<std::string, std::string> r;
    if (!impl_->recvShmReply("result", &r, msgId, 30000, "get_slice_data"))
        return false;
    if (r["ok"] != "1") return false;

    std::string payload;
    if (!impl_->shm->read(&payload)) return false;
    return decodeSliceResult(payload, ils, statusVec);
}

bool SimEngine::doSimulation()
{
    if (!impl_->started)
    {
        LOGW << "engine not started";
        return false;
    }

    const std::string msgId = impl_->sendCmdWithId("sim_func", {
        {"func", "do_simulation"}
    });

    std::map<std::string, std::string> r;
    if (!impl_->recvMatching("result", &r, msgId, 30000))
    {
        LOGE << impl_->worker.name << " do_simulation timeout";
        return false;
    }

    return r["ok"] == "1";
}

void SimEngine::shutdown()
{
    LOGI << "Shutting down simulation engine";
    impl_->cleanup();
}
