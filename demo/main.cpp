#include <string>

#include "log_helper.h"
#include "simlib_manager.h"
#include "tasks.h"
#include "utils.h"

int main()
{
    toolkit::logkit::set_program_name("sim_runner");
    toolkit::logkit::set_verbosity(10);

    const std::string dir = appDir();
    LOGD << "app lib path: " << dir;

    SimLibManager mgr;

    // task 0: load v1.0 sim lib 
    const bool ok0 = sim_task_0(dir, &mgr);

    // task 1: single load v2.0 sim lib
    const bool ok1 = sim_task_1(dir, &mgr);

    // task 2: reuse v1.0 sim lib
    // sim_task_2(dir, &mgr);
    
    return (ok0 && ok1) ? EXIT_SUCCESS : EXIT_FAILURE;
}
