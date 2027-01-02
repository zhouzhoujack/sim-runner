#include <gtest/gtest.h>

#include <cerrno>
#include <chrono>
#include <csignal>
#include <future>
#include <string>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "scoped_env_var.h"
#include "sim_engine.h"

namespace {
using namespace std::chrono;
using test_support::ScopedEnvVar;

std::string instance(const char* label)
{
    return std::string("reg_") + label + "_" + std::to_string(::getpid());
}

// Only accept a live direct child identified by the test library.
pid_t childPid(SimEngine& engine)
{
    SimLibInfo info;
    if (!engine.workerInfo(&info) || info.name != "worker_probe") return -1;
    const pid_t pid = std::stoi(info.version);
    if (pid <= 1) return -1;
    siginfo_t status{};
    if (::waitid(P_PID, pid, &status, WEXITED | WNOHANG | WNOWAIT) != 0 ||
        status.si_pid != 0) return -1;
    return pid;
}

bool reaped(pid_t pid)
{
    siginfo_t status{};
    return ::waitid(P_PID, pid, &status, WEXITED | WNOHANG | WNOWAIT) == -1 &&
           errno == ECHILD;
}

bool waitRunning(SimEngine& engine)
{
    const auto deadline = steady_clock::now() + seconds(2);
    while (steady_clock::now() < deadline)
    {
        int current = 0, total = 0;
        if (!engine.getProgress(&current, &total) || total != 2) return false;
        if (current == 1) return true;
        std::this_thread::sleep_for(milliseconds(2));
    }
    return false;
}

TEST(SmokeTest, InvalidSimulationLibrary)
{
    ScopedEnvVar debug("SIM_WORKER_WAIT_DEBUG", "0");
    ASSERT_EQ(0, ::access((appDir() + "/sim_worker").c_str(), X_OK));
    // The test module is a regular file, so a child path cannot be loaded.
    SimEngine engine(instance("badlib"), std::string(WORKER_PROBE_PATH) + "/missing.so");
    const auto start = steady_clock::now();
    EXPECT_FALSE(engine.start());
    EXPECT_TRUE(steady_clock::now() - start < seconds(5));
    EXPECT_FALSE(engine.requestCancel());
    engine.shutdown();
}

TEST(SmokeTest, WorkerCrashDuringSimulation)
{
    ScopedEnvVar mode("SIM_TEST_MODE", "crash");
    SimEngine engine(instance("crash"), WORKER_PROBE_PATH);
    ASSERT_TRUE(engine.start());
    const auto pid = childPid(engine);
    ASSERT_GT(pid, 1);
    const auto start = steady_clock::now();
    EXPECT_FALSE(engine.doSimulation());
    EXPECT_TRUE(steady_clock::now() - start < seconds(5));
    EXPECT_TRUE(reaped(pid));
    EXPECT_FALSE(engine.requestCancel());
    engine.shutdown();

    ScopedEnvVar recovered("SIM_TEST_MODE", "normal");
    ASSERT_TRUE(engine.start());
    EXPECT_TRUE(engine.doSimulation());
}

TEST(SmokeTest, WorkerCrashWhileIdle)
{
    SimEngine engine(instance("idle"), WORKER_PROBE_PATH);
    ASSERT_TRUE(engine.start());
    const auto pid = childPid(engine);
    ASSERT_GT(pid, 1);
    ASSERT_EQ(0, ::kill(pid, SIGKILL));
    siginfo_t status{};
    // Observe termination without taking the engine's waitpid result.
    ASSERT_EQ(0, ::waitid(P_PID, pid, &status, WEXITED | WNOWAIT));
    ASSERT_EQ(SIGKILL, status.si_status);
    // Both explicit recovery and automatic restart are acceptable. A
    // successful start must never refer to the dead worker.
    if (engine.start())
        EXPECT_TRUE(engine.setDbuu(1.0));
    engine.shutdown();
    EXPECT_TRUE(reaped(pid));
    ASSERT_TRUE(engine.start());
    EXPECT_TRUE(engine.setDbuu(1.0));
}

TEST(SmokeTest, CancelRunningSimulation)
{
    ScopedEnvVar mode("SIM_TEST_MODE", "cancel");
    SimEngine engine(instance("cancel"), WORKER_PROBE_PATH);
    ASSERT_TRUE(engine.start());
    auto task = std::async(std::launch::async, [&] { return engine.doSimulation(); });
    ASSERT_TRUE(waitRunning(engine));
    ASSERT_TRUE(engine.requestCancel());
    ASSERT_TRUE(task.wait_for(seconds(3)) == std::future_status::ready);
    EXPECT_FALSE(task.get());
    EXPECT_TRUE(engine.setDbuu(1.0));  // A cancelled job must not kill the worker.
}

TEST(SmokeTest, ConcurrentProgressAndSimulation)
{
    ScopedEnvVar mode("SIM_TEST_MODE", "progress");
    SimEngine engine(instance("progress"), WORKER_PROBE_PATH);
    ASSERT_TRUE(engine.start());
    auto task = std::async(std::launch::async, [&] { return engine.doSimulation(); });
    ASSERT_TRUE(waitRunning(engine));
    int current = 0, total = 0;
    ASSERT_TRUE(engine.getProgress(&current, &total));
    EXPECT_EQ(2, current);
    EXPECT_EQ(2, total);
    ASSERT_TRUE(task.wait_for(seconds(3)) == std::future_status::ready);
    EXPECT_TRUE(task.get());
}

TEST(SmokeTest, ConcurrentIntensityQueries)
{
    // The first query must have been copied out of SHM before issuing the
    // second. This also avoids two unsynchronised writes by the test itself.
    struct Signal {
        int fd = ::eventfd(0, EFD_NONBLOCK);
        ~Signal() { if (fd >= 0) ::close(fd); }
    } entered;
    ASSERT_GE(entered.fd, 0);
    ScopedEnvVar mode("SIM_TEST_MODE", "overlap");
    ScopedEnvVar descriptor("SIM_TEST_ENTERED_FD", std::to_string(entered.fd).c_str());
    SimEngine engine(instance("overlap"), WORKER_PROBE_PATH);
    ASSERT_TRUE(engine.start());
    const auto query = [&](double x) {
        std::vector<double> output;
        return engine.getIntensity({x}, {1.0}, &output) &&
               output.size() == 1 && output.front() == x;
    };
    auto first = std::async(std::launch::async, query, 11.0);
    struct pollfd signal{entered.fd, POLLIN, 0};
    ASSERT_EQ(1, ::poll(&signal, 1, 3000));
    ASSERT_TRUE(signal.revents & POLLIN);
    const bool second = query(22.0);
    EXPECT_TRUE(first.get());
    EXPECT_TRUE(second);
}

TEST(SmokeTest, MultipleEngineIsolation)
{
    SimEngine a(instance("left"), WORKER_PROBE_PATH);
    SimEngine b(instance("right"), WORKER_PROBE_PATH);
    ASSERT_TRUE(a.start());
    ASSERT_TRUE(b.start());
    ASSERT_TRUE(a.setDbuu(2.0));
    ASSERT_TRUE(b.setDbuu(3.0));
    std::vector<double> out;
    ASSERT_TRUE(a.getIntensity({5.0}, {1.0}, &out));
    ASSERT_EQ(1u, out.size());
    EXPECT_EQ(10.0, out.front());
    a.shutdown();
    ASSERT_TRUE(b.getIntensity({5.0}, {1.0}, &out));
    ASSERT_EQ(1u, out.size());
    EXPECT_EQ(15.0, out.front());
}

TEST(SmokeTest, RepeatedStartAndShutdown)
{
    SimEngine engine(instance("repeat"), WORKER_PROBE_PATH);
    for (int i = 0; i < 3; ++i)
    {
        ASSERT_TRUE(engine.start());
        const auto pid = childPid(engine);
        ASSERT_GT(pid, 1);
        ASSERT_TRUE(engine.start());
        EXPECT_EQ(pid, childPid(engine));
        ASSERT_TRUE(engine.doSimulation());
        engine.shutdown();
        engine.shutdown();
        EXPECT_TRUE(reaped(pid));
        EXPECT_FALSE(engine.requestCancel());
    }
}

TEST(SmokeTest, RejectsMismatchedCoordinates)
{
    // Without a live worker these calls fail even with valid coordinates.
    SimEngine engine(instance("coords"), WORKER_PROBE_PATH);
    ASSERT_TRUE(engine.start());
    std::vector<double> values;
    std::vector<bool> status;
    ASSERT_TRUE(engine.getIntensity({1.0}, {2.0}, &values));
    ASSERT_TRUE(engine.getSliceData({1.0}, {2.0}, &values, &status));
    EXPECT_FALSE(engine.getIntensity({1.0, 2.0}, {3.0}, &values));
    EXPECT_FALSE(engine.getSliceData({1.0}, {2.0, 3.0}, &values, &status));
}
} // namespace
