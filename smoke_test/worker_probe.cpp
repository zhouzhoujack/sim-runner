// Loaded only by sim_worker. Each process has its own control state.
#include "simlib_api.h"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <string>
#include <thread>
#include <sys/eventfd.h>
#include <unistd.h>

namespace {
std::atomic<bool> running{false};
std::atomic<bool> cancelled{false};
std::atomic<int> polls{0};
double scale = 1.0;

bool mode(const char* expected)
{
    const char* value = std::getenv("SIM_TEST_MODE");
    return value && std::string(value) == expected;
}
} // namespace

SIM_EXTERN_C const SimLibInfo* sim_lib_info()
{
    // Hand the parent this particular child's PID through the normal handshake.
    static const SimLibInfo info{"worker_probe", std::to_string(::getpid())};
    return &info;
}

SIM_EXTERN_C bool set_dbuu(double dbuu)
{
    scale = dbuu;
    return true;
}

SIM_EXTERN_C bool do_simulation()
{
    if (mode("crash"))
    {
        std::raise(SIGKILL);
        return false;
    }
    if (!mode("cancel") && !mode("progress"))
        return true;

    running.store(true);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!cancelled.load() && std::chrono::steady_clock::now() < deadline)
    {
        if (mode("progress") && polls.load() >= 2)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    running.store(false);
    // A missed cancellation must fail the test, even if its watchdog expires.
    return !cancelled.load();
}

SIM_EXTERN_C void request_cancel()
{
    cancelled.store(true);
}

SIM_EXTERN_C bool get_progress(int* current, int* total)
{
    *total = 2;
    *current = running.load() ? ++polls : 0;
    return true;
}

SIM_EXTERN_C bool get_intensity(const std::vector<double>& xs,
                                const std::vector<double>& ys,
                                std::vector<double>* values)
{
    // Keep the first call in flight while another caller uses the same engine.
    if (mode("overlap") && !xs.empty() && xs.front() == 11.0)
    {
        const char* fd = std::getenv("SIM_TEST_ENTERED_FD");
        if (!fd || ::eventfd_write(std::atoi(fd), 1) != 0) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
    }
    if (xs.size() != ys.size()) return false;
    *values = xs;
    for (auto& value : *values) value *= scale;
    return true;
}

SIM_EXTERN_C bool get_slice_data(const std::vector<double>& xs,
                                 const std::vector<double>& ys,
                                 std::vector<double>* values, std::vector<bool>* status)
{
    if (!get_intensity(xs, ys, values)) return false;
    status->assign(xs.size(), true);
    return true;
}
