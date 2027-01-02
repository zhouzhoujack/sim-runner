#include <gtest/gtest.h>

#include <cstdlib>
#include <string>

#include "simlib_utils.h"
#include "pattern_transfer.h"
#include "ipc_shm.h"

using pattern_transfer::Receiver;
using pattern_transfer::sendChunks;

namespace {

class ScopedEnvVar
{
public:
    ScopedEnvVar(const char* name, const char* value) : name_(name)
    {
        const char* old = std::getenv(name);
        if (old)
        {
            hadOld_ = true;
            old_ = old;
        }
        setenv(name, value, 1);
    }

    ~ScopedEnvVar()
    {
        if (hadOld_)
            setenv(name_.c_str(), old_.c_str(), 1);
        else
            unsetenv(name_.c_str());
    }

private:
    std::string name_;
    std::string old_;
    bool hadOld_ = false;
};

} // namespace

TEST(PatternTransfer, BinaryBoundaries)
{
    const std::size_t cap = 65528;
    for (std::size_t size : {cap - 1, cap, cap + 1, 2 * cap, 2 * cap + 17})
    {
        std::string data(size, '\0');
        for (std::size_t i = 0; i < size; ++i)
            data[i] = static_cast<char>(i % 251);
        Receiver receiver;
        std::size_t sent = 0, commits = 0;
        auto commit = [&](const std::string& bytes) {
            ++commits;
            return data == bytes;
        };
        ASSERT_TRUE(sendChunks(data, cap, [&](std::size_t offset, const std::string& part) {
            ++sent;
            return receiver.accept("a", offset, data.size(), part, commit);
        }));
        EXPECT_EQ(sent, (size + cap - 1) / cap);
        EXPECT_EQ(commits, 1u);
    }
}

TEST(PatternTransfer, RejectsInvalidSizes)
{
    std::size_t n = 0;
    EXPECT_FALSE(pattern_transfer::parseSize("", n));
    EXPECT_FALSE(pattern_transfer::parseSize("-1", n));
    EXPECT_FALSE(pattern_transfer::parseSize("123x", n));
    EXPECT_FALSE(pattern_transfer::parseSize(std::string(80, '9'), n));
    ASSERT_TRUE(pattern_transfer::parseSize("65528", n));
    EXPECT_EQ(n, 65528u);
    EXPECT_FALSE(sendChunks("abc", 0, [](std::size_t, const std::string&) { return true; }));
}

TEST(PatternTransfer, StopsAtFirstMissingAck)
{
    int count = 0;
    EXPECT_FALSE(sendChunks("abcdef", 2, [&](std::size_t, const std::string&) {
        return ++count < 2;
    }));
    EXPECT_EQ(count, 2);
}

TEST(PatternTransfer, RejectsInvalidSequenceWithoutCommit)
{
    Receiver receiver;
    int commits = 0;
    auto commit = [&](const std::string&) { ++commits; return true; };
    EXPECT_FALSE(receiver.accept("a", 1, 3, "bc", commit));
    ASSERT_TRUE(receiver.accept("a", 0, 3, "a", commit));
    EXPECT_FALSE(receiver.accept("a", 0, 3, "a", commit));
    ASSERT_TRUE(receiver.accept("b", 0, 3, "a", commit));
    EXPECT_FALSE(receiver.accept("c", 1, 3, "bc", commit));
    ASSERT_TRUE(receiver.accept("d", 0, 3, "a", commit));
    EXPECT_FALSE(receiver.accept("d", 1, 4, "bcd", commit));
    EXPECT_FALSE(receiver.accept("e", 0, 2, "abc", commit));
    EXPECT_EQ(commits, 0);
}

TEST(PatternTransfer, NewTransferReplacesIncompleteData)
{
    Receiver receiver;
    std::string installed = "old";
    auto commit = [&](const std::string& bytes) { installed = bytes; return true; };
    ASSERT_TRUE(receiver.accept("a", 0, 10, "partial", commit));
    EXPECT_EQ(installed, "old");
    ASSERT_TRUE(receiver.accept("b", 0, 3, "new", commit));
    EXPECT_EQ(installed, "new");
}

TEST(PatternTransfer, PropagatesFinalCommitFailure)
{
    Receiver receiver;
    EXPECT_FALSE(receiver.accept("a", 0, 3, "abc", [](const std::string&) { return false; }));
    EXPECT_TRUE(receiver.accept("b", 0, 3, "xyz", [](const std::string& s) { return s == "xyz"; }));
}

TEST(PatternTransfer, LayoutCodecRoundTripWithLayersAndHoles)
{
    ScopedEnvVar shmSizeEnv("SIM_SHM_SIZE", "16K");

    LayoutPolysMap input;
    for (int i = 0; i < 2048; ++i)
    {
        const double x = i * 2.0;
        SimPolygon p;
        p.outer().emplace_back(x, 0);
        p.outer().emplace_back(x, 1);
        p.outer().emplace_back(x + 1, 1);
        p.outer().emplace_back(x + 1, 0);
        p.outer().emplace_back(x, 0);
        input[i < 1024 ? 1 : 2][i < 1024 ? 0 : 3].push_back(std::move(p));
    }
    auto& holes = input[2][3].back().inners();
    holes.resize(1);
    holes.front().emplace_back(4094.1, 0.1);
    holes.front().emplace_back(4094.9, 0.1);
    holes.front().emplace_back(4094.9, 0.9);
    holes.front().emplace_back(4094.1, 0.9);
    holes.front().emplace_back(4094.1, 0.1);

    const auto encoded = encodeLayoutPolys(input);
    
    Receiver receiver;
    LayoutPolysMap output;
    int calls = 0;
    auto commit = [&](const std::string& bytes) {
        ++calls;
        return decodeLayoutPolys(bytes, &output);
    };
    
    const auto capacity = maxShmSize() - IpcShm::headerBytes();

    ASSERT_GT(capacity, 0u);
    ASSERT_TRUE(sendChunks(encoded, capacity, [&](std::size_t offset, const std::string& part) {
        return receiver.accept("layout", offset, encoded.size(), part, commit);
    }));

    EXPECT_EQ(calls, 1);
    EXPECT_EQ(output.size(), 2u);
    ASSERT_TRUE(output.at(2).at(3).size() == 1024u);
    EXPECT_EQ(output.at(2).at(3).back().inners().size(), 1u);
    EXPECT_EQ(encodeLayoutPolys(output), encoded);
}
