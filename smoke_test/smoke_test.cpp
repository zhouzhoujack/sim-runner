#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <unistd.h>

#include "sim_engine.h"
#include "ipc_shm.h"
#include "scoped_env_var.h"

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
    // Configure before start so both processes inherit the same slot size.
    test_support::ScopedEnvVar shmSize("SIM_SHM_SIZE", "64K");
    const auto capacity = maxShmSize() - IpcShm::headerBytes();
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
    ASSERT_TRUE(encodeLayoutPolys(small).size() <= capacity);
    ASSERT_GT(encodeLayoutPolys(large).size(), 2 * capacity);

    for (int step = 0; step < 3; ++step)
    {
        const bool big = step == 1;
        const auto& layout = big ? large : small;
        ASSERT_TRUE(engine.setPolys(layout));
        SimPolygons expected, actual;
        for (const auto& layer : layout)
            for (const auto& dt : layer.second)
                expected.insert(expected.end(), dt.second.begin(), dt.second.end());
        if (big)
            ASSERT_GT(encodePolygons(expected).size(), 2 * capacity);
        ASSERT_TRUE(engine.getContourPolys(&actual));
        EXPECT_EQ(encodePolygons(actual), encodePolygons(expected));
        std::vector<double> intensity;
        ASSERT_TRUE(engine.getIntensity({0.5, 2048.5, 4094.5}, {0.5, 0.5, 0.5}, &intensity));
        ASSERT_EQ(intensity.size(), 3u);
        EXPECT_DOUBLE_EQ(intensity[0], 1.0);
        EXPECT_NEAR(intensity[1], big ? 1.0 : 0.0, 1e-8);
        EXPECT_NEAR(intensity[2], big ? 1.0 : 0.0, 1e-8);
    }
    engine.shutdown();
}

TEST(SmokeTest, ContourCrossesRingAndEndsOnChunkBoundary)
{
    test_support::ScopedEnvVar shmSize("SIM_SHM_SIZE", "16K");
    ASSERT_EQ(maxShmSize(), 16u * 1024u);
    const auto path = appDir() + "/../sim-libs/0.1.0/lib/libsimlib.so.0.1.0";
    SimEngine engine("contour_" + std::to_string(getpid()), path);
    ASSERT_TRUE(engine.start());
    ASSERT_TRUE(engine.setDbuu(1000.0));
    ASSERT_TRUE(engine.setSimBox(SimBox(SimPoint(0, 0), SimPoint(10000, 10))));

    // POLS header + ring count + point count = 16 bytes. Subdivide the
    // top edge so one polygon fills two slots without an empty third pull.
    const auto capacity = maxShmSize() - IpcShm::headerBytes();
    const auto points = (2 * capacity - 16) / (2 * sizeof(double));
    LayoutPolysMap layout;
    auto& input = layout[1][0];
    input.emplace_back();
    auto& ring = input.front().outer();
    ring.emplace_back(0, 0);
    for (std::size_t x = 0; x < points - 3; ++x)
        ring.emplace_back(x, 8);
    ring.emplace_back(points - 4, 0);
    ring.emplace_back(0, 0);
    ASSERT_EQ(encodePolygons(input).size(), 2 * capacity);

    SimPolygons result;
    ASSERT_TRUE(engine.setPolys(layout));
    ASSERT_TRUE(engine.getContourPolys(&result));
    EXPECT_EQ(encodePolygons(result), encodePolygons(input));

    // The hole adds a short tail. Reusing the output must replace it.
    input.front().inners().resize(1);
    auto& hole = input.front().inners().front();
    hole.emplace_back(1, 1);
    hole.emplace_back(2, 1);
    hole.emplace_back(2, 2);
    hole.emplace_back(1, 2);
    hole.emplace_back(1, 1);
    ASSERT_TRUE(engine.setPolys(layout));
    ASSERT_TRUE(engine.getContourPolys(&result));
    EXPECT_EQ(encodePolygons(result), encodePolygons(input));

    ASSERT_TRUE(engine.setPolys({}));
    ASSERT_TRUE(engine.getContourPolys(&result));
    EXPECT_TRUE(result.empty());
    engine.shutdown();
}

TEST(SmokeTest, RejectsShmReuseAfterQueryTimeout)
{
    SimEngine engine("late_reply_" + std::to_string(getpid()), LATE_REPLY_SIMLIB_PATH);
    ASSERT_TRUE(engine.start());
    ASSERT_TRUE(engine.setPolys({}));

    std::vector<double> result;
    const auto start = std::chrono::steady_clock::now();
    EXPECT_FALSE(engine.getIntensity({0.5}, {0.5}, &result));
    // A missing simulation symbol or a crashed worker must not pass as a timeout.
    EXPECT_TRUE(std::chrono::steady_clock::now() - start >= std::chrono::seconds(30));
    EXPECT_FALSE(engine.setPolys({}));
    EXPECT_FALSE(engine.setDbuu(1000.0));
    engine.shutdown();

    ASSERT_TRUE(engine.start());
    EXPECT_TRUE(engine.setPolys({}));
    engine.shutdown();
}
