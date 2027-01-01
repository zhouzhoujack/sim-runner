#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <utility>

namespace pattern_transfer {

// One producer per Simulator. Returning from send() means the consumer has
// already copied the part, so that the same shared slot can be reused.
template <class Send>
bool sendChunks(const std::string& payload, std::size_t capacity, Send send)
{
    if (payload.empty() || capacity == 0)
        return false;
    for (std::size_t offset = 0; offset < payload.size(); )
    {
        const auto count = std::min(capacity, payload.size() - offset);
        if (!send(offset, payload.substr(offset, count)))
            return false;
        offset += count;
    }
    return true;
}

inline bool parseSize(const std::string& value, std::size_t& size)
{
    size = 0;
    for (char ch : value)
    {
        if (ch < '0' || ch > '9') return false;
        const auto digit = static_cast<std::size_t>(ch - '0');
        if (size > (std::numeric_limits<std::size_t>::max() - digit) / 10)
            return false;
        size = size * 10 + digit;
    }
    return !value.empty();
}

class Receiver
{
public:
    void reset()
    {
        id_.clear();
        total_ = 0;
        std::string().swap(bytes_);
    }

    // Only commit a complete encoded layout. A new transfer supersedes
    // any abandoned one. Do not allocate based on an unverified total.
    template <class Commit>
    bool accept(const std::string& id, std::size_t offset, std::size_t total,
                const std::string& part, Commit commit)
    {
        if (offset == 0 && id != id_)
        {
            reset();
            id_ = id;
            total_ = total;
        }
        if (id.empty() || id != id_ || total != total_ || part.empty() ||
            offset != bytes_.size() || offset >= total || part.size() > total - offset)
        {
            reset();
            return false;
        }

        bytes_.append(part);
        if (bytes_.size() < total_)
            return true;

        std::string complete;
        complete.swap(bytes_);
        reset();
        return commit(complete);
    }

private:
    std::string id_;
    std::size_t total_ = 0;
    std::string bytes_;
};

} // namespace pattern_transfer
