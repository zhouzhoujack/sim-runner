#include <string>

#include "glog_helper.h"
#include "simlib_manager.h"
#include "tasks.h"
#include "utils.h"

int main(int argc, char** argv)
{
    google::InitGoogleLogging(argv[0]);
    FLAGS_logtostderr = true;
    google::InstallPrefixFormatter(&MyPrefixFormatter);

    const std::string dir = appDir();
    LOGI << "sim lib path: " << dir;

    {
        SimLibManager mgr;

        // single load v1.0 sim lib —— 完整流程走 task_common 的公用函数，仅保留 v1 特有参数/版图
        sim_task_0(dir, &mgr);

        // single load v2.0 sim lib —— 完整流程走 task_common 的公用函数，仅保留 v2 特有参数/版图
        sim_task_1(dir, &mgr);

        // task 2：复用 v1.0 sim lib —— 用不同工艺参数跑仿真
        sim_task_2(dir, &mgr);
    }   // mgr(含各 SimEngine/worker 句柄)在此析构，日志仍在自定义前缀内

    google::ShutdownGoogleLogging();
    return 0;
}
