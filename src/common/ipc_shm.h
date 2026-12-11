#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/shared_memory_object.hpp>

// Max bytes of a bulk payload that can live in one shared-memory region.
constexpr std::size_t kMaxShmSize = 1 << 16;  // 64 KiB

using SharedMemory = boost::interprocess::shared_memory_object;
using Mapped_Region = boost::interprocess::mapped_region;

class IpcShm
{
public:
    IpcShm() = default;
    IpcShm(const std::string& name, std::size_t maxBytes);

    ~IpcShm();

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