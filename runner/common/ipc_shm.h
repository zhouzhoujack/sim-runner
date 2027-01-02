#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/shared_memory_object.hpp>

// Default total mapped bytes, including two uint32_t header fields.
constexpr std::size_t kDefaultShmSize = 1 << 24;  // 16 MiB

// Returns the configured shared memory size. Override with SIM_SHM_SIZE
// (bytes, or a number with optional K/M/G suffix); invalid values fall back
// to kDefaultShmSize.
std::size_t maxShmSize();

using SharedMemory = boost::interprocess::shared_memory_object;
using Mapped_Region = boost::interprocess::mapped_region;

class IpcShm
{
public:
    IpcShm() = default;
    IpcShm(const std::string& name, std::size_t maxBytes);

    ~IpcShm();

    static constexpr std::size_t headerBytes() noexcept { return 2 * sizeof(std::uint32_t); }
    std::size_t payloadCapacity() const noexcept
    {
        return capacity_ >= headerBytes() ? capacity_ - headerBytes() : 0;
    }

    bool write(const std::string& bytes);

    bool read(std::string* bytes);

private:
    std::string name_;
    SharedMemory shm_;  
    Mapped_Region region_;      
    std::size_t capacity_ = 0;
};

class IpcShmHelper
{
public:
    static std::unique_ptr<IpcShm> openOrCreate(const std::string& name, std::size_t maxBytes);

    static void remove(const std::string& name);
};