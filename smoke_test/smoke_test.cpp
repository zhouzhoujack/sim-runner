#include <gtest/gtest.h>

#include <string>
#include <unistd.h>

#include "sim_engine.h"

TEST(SmokeTest, StartsWorkerAndLoadsSimlib)
{
    const std::string dir = appDir();
    const std::string libPath = dir + "/../sim-libs/0.1.0/lib/libsimlib.so.0.1.0";

    SimEngine engine("smoke_engine_" + std::to_string(getpid()), libPath);
    ASSERT_TRUE(engine.start());

    SimLibInfo info;
    ASSERT_TRUE(engine.workerInfo(&info));
    EXPECT_EQ(info.name, "simlib");
    EXPECT_EQ(info.version, "0.1.0");

    EXPECT_TRUE(engine.setDbuu(1000.0));

    engine.shutdown();
}
