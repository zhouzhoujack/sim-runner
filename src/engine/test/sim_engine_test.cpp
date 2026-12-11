#include <gtest/gtest.h>

#include <string>
#include <unistd.h>
#include <vector>

#include "sim_engine.h"

TEST(SimEngineTest, OperationsRequireAStartedWorker)
{
    SimEngine engine("gtest_unstarted_" + std::to_string(getpid()), "");
    SimParams params;
    SimBox box(SimPoint(0.0, 0.0), SimPoint(1.0, 1.0));
    LayoutPolysMap polygons;
    std::vector<double> values;
    std::vector<bool> statuses;
    SimPolygons contours;
    int current = 0;
    int total = 0;

    EXPECT_FALSE(engine.configure(params));
    EXPECT_FALSE(engine.set_dbuu(1.0));
    EXPECT_FALSE(engine.set_simBox(box));
    EXPECT_FALSE(engine.set_polys(polygons));
    EXPECT_FALSE(engine.getIntensity({}, {}, &values));
    EXPECT_FALSE(engine.getContourPolys(&contours));
    EXPECT_FALSE(engine.getSliceData({}, {}, &values, &statuses));
    EXPECT_FALSE(engine.doSimulation());
    EXPECT_FALSE(engine.requestCancel());
    EXPECT_FALSE(engine.getProgress(&current, &total));
}

TEST(SimEngineTest, WorkerInfoIsAvailableBeforeStart)
{
    SimEngine engine("gtest_info_" + std::to_string(getpid()), "");
    SimLibInfo info;

    EXPECT_TRUE(engine.workerInfo(&info));
    EXPECT_TRUE(info.name.empty());
    EXPECT_TRUE(info.version.empty());
    EXPECT_TRUE(engine.workerInfo(nullptr));
}