#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <string>

#include "ipc_shm.h"
#include "scoped_env_var.h"
#include "simlib_utils.h"

namespace {
using test_support::ScopedEnvVar;

TEST(IpcShmTest, ParsesValidSizes)
{
    const auto check = [](const char* value, std::size_t expected) {
        ScopedEnvVar size("SIM_SHM_SIZE", value);
        EXPECT_EQ(expected, maxShmSize());
    };
    
    check("4096", 4096u);
    check("64k", 64u * 1024);
    check("2M", 2u * 1024 * 1024);
    check("1g", 1u << 30);
    check("8", kDefaultShmSize);  // No room after the header.
}

TEST(IpcShmTest, RejectsNegativeSize)
{
    // Parse only. Never try to map the value returned by a broken parser.
    ScopedEnvVar size("SIM_SHM_SIZE", "-1");
    EXPECT_EQ(kDefaultShmSize, maxShmSize());
}

TEST(IpcShmTest, RejectsOverflowSize)
{
    const auto limit = std::to_string(std::numeric_limits<std::size_t>::max());
    {
        ScopedEnvVar size("SIM_SHM_SIZE", (limit + "0").c_str());
        EXPECT_EQ(kDefaultShmSize, maxShmSize());
    }
    {
        ScopedEnvVar size("SIM_SHM_SIZE", (limit + "K").c_str());
        EXPECT_EQ(kDefaultShmSize, maxShmSize());
    }
}

TEST(SimCodecTest, RejectsInvalidVersion)
{
    SimParams params;
    LayoutPolysMap layout;
    auto p = encodeParams(params);
    auto l = encodeLayoutPolys(layout);
    ASSERT_TRUE(decodeParams(p, &params));
    ASSERT_TRUE(decodeLayoutPolys(l, &layout));

    // Keep magic and content valid. Only the second uint32_t is the version.
    const std::uint32_t unsupported = 0xffffffffu;
    ASSERT_GE(p.size(), 2 * sizeof(unsupported));
    ASSERT_GE(l.size(), 2 * sizeof(unsupported));
    std::memcpy(&p[sizeof(unsupported)], &unsupported, sizeof(unsupported));
    std::memcpy(&l[sizeof(unsupported)], &unsupported, sizeof(unsupported));
    EXPECT_FALSE(decodeParams(p, &params));
    EXPECT_FALSE(decodeLayoutPolys(l, &layout));
}

TEST(SimCodecTest, RejectsTruncatedPayload)
{
    SimParams params;
    LayoutPolysMap layout;
    layout[1][0].emplace_back();
    auto& ring = layout[1][0].front().outer();
    ring.emplace_back(0, 0);
    ring.emplace_back(0, 1);
    ring.emplace_back(1, 0);
    ring.emplace_back(0, 0);
    const auto p = encodeParams(params);
    const auto l = encodeLayoutPolys(layout);
    ASSERT_TRUE(decodeParams(p, &params));
    ASSERT_TRUE(decodeLayoutPolys(l, &layout));

    for (std::size_t n = 0; n < p.size(); ++n)
        EXPECT_FALSE(decodeParams(p.substr(0, n), &params));

    for (std::size_t n = 0; n < l.size(); ++n)
        EXPECT_FALSE(decodeLayoutPolys(l.substr(0, n), &layout));
}
} // namespace
