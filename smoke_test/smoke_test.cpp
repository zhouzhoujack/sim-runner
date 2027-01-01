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

TEST(SmokeTest, ReplacesSmallAndMultiChunkLayouts)
{
    const auto path = appDir() + "/../sim-libs/0.1.0/lib/libsimlib.so.0.1.0";
    SimEngine engine("layout_smoke_" + std::to_string(getpid()), path);
    ASSERT_TRUE(engine.start());
    ASSERT_TRUE(engine.setDbuu(1000.0));
    ASSERT_TRUE(engine.setSimBox(SimBox(SimPoint(0, 0), SimPoint(4100, 2))));

    // The mock library samples the installed pattern directly.
    // Probe only a few points so the response fits the ordinary shm slot.
    auto makeLayout = [](int count) {
        LayoutPolysMap layout;
        for (int i = 0; i < count; ++i)
        {
            const double x = 2.0 * i;
            SimPolygon p;
            p.outer().emplace_back(x, 0);
            p.outer().emplace_back(x, 1);
            p.outer().emplace_back(x + 1, 1);
            p.outer().emplace_back(x + 1, 0);
            p.outer().emplace_back(x, 0);
            layout[i < 1024 ? 1 : 2][0].push_back(std::move(p));
        }
        return layout;
    };
    auto small = makeLayout(1);
    auto large = makeLayout(2048);
    ASSERT_GT(encodeLayoutPolys(large).size(), 2u * 65536u);

    for (int step = 0; step < 3; ++step)
    {
        const bool big = step == 1;
        ASSERT_TRUE(engine.setPolys(big ? large : small));
        std::vector<double> intensity;
        ASSERT_TRUE(engine.getIntensity({0.5, 2048.5, 4094.5}, {0.5, 0.5, 0.5}, &intensity));
        ASSERT_EQ(intensity.size(), 3u);
        EXPECT_DOUBLE_EQ(intensity[0], 1.0);
        EXPECT_NEAR(intensity[1], big ? 1.0 : 0.0, 1e-8);
        EXPECT_NEAR(intensity[2], big ? 1.0 : 0.0, 1e-8);
    }
    engine.shutdown();
}
