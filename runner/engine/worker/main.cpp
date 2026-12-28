#include <unistd.h> 

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>

#include "log_helper.h"

#include "sim_worker.h"

namespace {

bool workerDebugWaitEnabled()
{
    const char* v = std::getenv("SIM_WORKER_WAIT_DEBUG");
    return v && v[0] != '\0' && std::string(v) != "0";
}

bool debuggerAttached()
{
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line))
    {
        if (line.compare(0, 10, "TracerPid:") == 0)
            return std::atoi(line.c_str() + 10) != 0;
    }
    return false;
}

} // namespace

int main(int argc, char** argv)
{
    toolkit::logkit::set_program_name("sim_worker");

    if (argc < 4)
    {
        LOGE << "Usage: sim_worker <name> <simulation library path> <response queue name>";
        return 2;
    }

    std::string worker_name = argv[1];
    std::string lib_path = argv[2];
    std::string queue_name = argv[3];

    const pid_t pid = getpid();
    LOGI << "name: " << worker_name << " lib: " << lib_path << " queue: " << queue_name << " pid: " << pid;

    if (workerDebugWaitEnabled())
    {
        LOGI << "SIM_WORKER_WAIT_DEBUG set, waiting for debugger attach: gdb -p " << pid;
        while (!debuggerAttached())
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        LOGI << "debugger attached, continuing";
    }

    bool ok = false;
    {
        SimWorker worker(worker_name, lib_path, queue_name);
        ok = worker.run();

        LOGD << "stop with code: " << ok;
    }  

    return ok;
}
