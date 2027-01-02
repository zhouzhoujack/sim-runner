#include <gtest/gtest.h>

#include <string>
#include <unistd.h>
#include <vector>

#include "sim_engine.h"
#include "ipc_msg_queue.h"
#include "ipc_shm.h"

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
    EXPECT_FALSE(engine.setDbuu(1.0));
    EXPECT_FALSE(engine.setSimBox(box));
    EXPECT_FALSE(engine.setPolys(polygons));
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

TEST(IpcMsgQueueTest, TimedReceiveAllowsRetryAfterTimeout)
{
    const std::string name = "timed_recv_" + std::to_string(getpid());
    IpcMsgQueueHelper::remove(name);
    auto queue = IpcMsgQueueHelper::openOrCreate(name, 4, 128);
    IpcMsgQueueHelper::remove(name); // keep the open handle, unlink the test name
    std::string msg = "unchanged";
    EXPECT_FALSE(queue->timedReceive(&msg, 5));
    EXPECT_EQ(msg, "unchanged");
    const std::string payload("a\0b", 3);
    ASSERT_TRUE(queue->trySend(payload));
    ASSERT_TRUE(queue->timedReceive(&msg, 1000));
    EXPECT_EQ(msg, payload);
    EXPECT_FALSE(queue->timedReceive(&msg, 0));
}

TEST(IpcShmTest, ReadsOnlyCurrentLengthAfterShorterWrites)
{
    const auto name = "short_write_" + std::to_string(getpid());
    IpcShm shm(name, IpcShm::headerBytes() + 128);
    IpcShmHelper::remove(name);

    const std::string full(shm.payloadCapacity(), 'x');
    const std::string small("a\0b", 3);
    std::string out;
    ASSERT_TRUE(shm.write(full));
    EXPECT_FALSE(shm.write(full + "x"));
    ASSERT_TRUE(shm.read(&out));
    EXPECT_EQ(out, full);
    ASSERT_TRUE(shm.write(small));
    ASSERT_TRUE(shm.read(&out));
    EXPECT_EQ(out, small);
    ASSERT_TRUE(shm.write(""));
    ASSERT_TRUE(shm.read(&out));
    EXPECT_TRUE(out.empty());
}
