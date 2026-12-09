#include <unistd.h> 

#include "glog_helper.h"

#include "sim_worker.h"

int main(int argc, char** argv)
{
    google::InitGoogleLogging(argv[0]);
    FLAGS_logtostderr = true;
    google::InstallPrefixFormatter(&MyPrefixFormatter);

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
    }   // ~SimWorker() 在此析构（Shutdown 之前），析构日志仍在自定义前缀内

    google::ShutdownGoogleLogging();
    
    return ok;
}
