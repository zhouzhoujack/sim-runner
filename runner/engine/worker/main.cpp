#include <unistd.h> 

#include "log_helper.h"

#include "sim_worker.h"

int main(int argc, char** argv)
{
    toolkit::logkit::program_name("sim_worker");

    if (argc < 4)
    {
        LOGE << "Usage: sim_worker <name> <simulation library path> <response queue name>";
        return 2;
    }

    std::string worker_name = argv[1];
    std::string lib_path = argv[2];
    std::string queue_name = argv[3];

    LOGI << "[worker] " << "name: " << worker_name << " lib: " << lib_path << " queue: " << queue_name;

    bool ok = false;
    {
        SimWorker worker(worker_name, lib_path, queue_name);
        ok = worker.run();

        LOGI << "[worker] stop with code: " << ok;
    }   // ~SimWorker() 在此析构，worker 资源在 main 返回前释放

    return ok;
}
