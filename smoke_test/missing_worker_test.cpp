#include <gtest/gtest.h>

#include <cerrno>
#include <string>
#include <unistd.h>

#include "sim_engine.h"

TEST(SmokeTest, WorkerExecutableNotFound)
{
    const std::string path = appDir() + "/sim_worker";
    const int rc = ::access(path.c_str(), F_OK);
    const int error = errno;
    ASSERT_EQ(-1, rc);
    ASSERT_EQ(ENOENT, error);
    SimEngine engine("missing_exe_" + std::to_string(::getpid()), "unused.so");
    EXPECT_FALSE(engine.start());
    engine.shutdown();
}
