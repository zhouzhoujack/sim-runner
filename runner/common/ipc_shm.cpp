#include "ipc_shm.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace
{

constexpr uint32_t kShmMagic = 0x53494D50u; 
constexpr std::size_t kHeaderBytes = IpcShm::headerBytes();

std::size_t envShmSize()
{
    const char* raw = std::getenv("SIM_SHM_SIZE");
    if (!raw || *raw == '\0')
        return kDefaultShmSize;

    std::string value(raw);
    std::size_t multiplier = 1;
    switch (value.back())
    {
    case 'k':
    case 'K':
        multiplier = 1024;
        value.pop_back();
        break;
    case 'm':
    case 'M':
        multiplier = 1024 * 1024;
        value.pop_back();
        break;
    case 'g':
    case 'G':
        multiplier = 1024 * 1024 * 1024;
        value.pop_back();
        break;
    default:
        break;
    }

    if (value.empty())
        return kDefaultShmSize;
    for (char ch : value)
    {
        if (ch < '0' || ch > '9')
            return kDefaultShmSize;
    }

    errno = 0;
    char* end = nullptr;
    const unsigned long long number = std::strtoull(value.c_str(), &end, 10);
    if (errno != 0 || end != value.c_str() + value.size() || number == 0 ||
        number > (std::numeric_limits<std::size_t>::max() / multiplier))
        return kDefaultShmSize;

    const std::size_t size = static_cast<std::size_t>(number) * multiplier;
    return size > IpcShm::headerBytes() ? size : kDefaultShmSize;
}

}  // namespace

std::size_t maxShmSize()
{
    return envShmSize();
}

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
    // read() validates len and only copies that prefix. The unused tail
    // is unspecified, so small requests need not touch the entire mapping.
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

