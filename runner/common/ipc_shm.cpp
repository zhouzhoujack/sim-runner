#include "ipc_shm.h"

#include <cstring>

namespace
{

constexpr uint32_t kShmMagic = 0x53494D50u; 
constexpr std::size_t kHeaderBytes = IpcShm::headerBytes();

}  // namespace

// ---------------------------------------------------------------------------
// IpcShm implementation

IpcShm::IpcShm(const std::string& name, std::size_t maxByte)
{
    shm_ = SharedMemory(boost::interprocess::open_or_create, name.c_str(), boost::interprocess::read_write);
    shm_.truncate(maxByte);
    region_ = Mapped_Region(shm_, boost::interprocess::read_write);
    capacity_ = region_.get_size();
}

IpcShm::~IpcShm(){

}

bool IpcShm::write(const std::string& bytes)
{
    if (capacity_ < kHeaderBytes || bytes.size() > payloadCapacity() || bytes.size() > UINT32_MAX)
        return false;

    char* base = static_cast<char*>(region_.get_address());
    const uint32_t magic = kShmMagic;
    const uint32_t len = static_cast<uint32_t>(bytes.size());

    std::memcpy(base, &magic, sizeof(magic));
    std::memcpy(base + sizeof(magic), &len, sizeof(len));
    std::memcpy(base + kHeaderBytes, bytes.data(), bytes.size());
    // Clear the tail so a partial read can never see stale bytes.
    std::memset(base + kHeaderBytes + bytes.size(), 0, capacity_ - kHeaderBytes - bytes.size());
    return true;
}

bool IpcShm::read(std::string* bytes)
{
    if (!bytes || capacity_ < kHeaderBytes)
        return false;
    const char* base = static_cast<const char*>(region_.get_address());
    uint32_t magic = 0;
    uint32_t len = 0;
    std::memcpy(&magic, base, sizeof(magic));
    std::memcpy(&len, base + sizeof(magic), sizeof(len));

    if (magic != kShmMagic)
        return false;

    if (len > capacity_ - kHeaderBytes)
        return false;

    bytes->assign(base + kHeaderBytes, len);

    return true;
}

// ---------------------------------------------------------------------------
// IpcShmHelper implementation

std::unique_ptr<IpcShm> IpcShmHelper::openOrCreate(const std::string& name, std::size_t maxBytes)
{
    auto shm = std::make_unique<IpcShm>(name, maxBytes);
    return shm;
}

void IpcShmHelper::remove(const std::string& name)
{
    SharedMemory::remove(name.c_str());
}

