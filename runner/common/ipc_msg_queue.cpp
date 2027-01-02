#include "ipc_msg_queue.h"

#include <atomic>
#include <boost/date_time/posix_time/posix_time.hpp>

// ---------------------------------------------------------------------------
// IpcMsgQueue implementation

IpcMsgQueue::IpcMsgQueue(const std::string& name):
    mq_(boost::interprocess::open_only, name.c_str())
{
    
}

IpcMsgQueue::IpcMsgQueue(const std::string& name, int maxNumMsg, int maxMsgSize):
    mq_(boost::interprocess::open_or_create, name.c_str(), maxNumMsg, maxMsgSize)
{
   
}

IpcMsgQueue::~IpcMsgQueue()
{

}

bool IpcMsgQueue::send(const std::string& msg, unsigned priority)
{
    mq_.send(msg.data(), msg.size(), priority);
    return true;
}

bool IpcMsgQueue::trySend(const std::string& msg, unsigned priority)
{
    return mq_.try_send(msg.data(), msg.size(), priority);
}

bool IpcMsgQueue::tryReceive(std::string* msg)
{
    if (!msg) 
        return false;

    std::vector<char> buf(mq_.get_max_msg_size());
    bg_message_queue::size_type sz = 0;
    unsigned prio = 0;

    if (!mq_.try_receive(buf.data(), buf.size(), sz, prio)) 
        return false;

    msg->assign(buf.data(), sz);
    
    return true;
}

bool IpcMsgQueue::timedReceive(std::string* msg, int timeoutMs)
{
    if (!msg || timeoutMs < 0)
        return false;
    if (timeoutMs == 0)
        return tryReceive(msg);

    std::vector<char> buf(mq_.get_max_msg_size());
    bg_message_queue::size_type size = 0;
    unsigned priority = 0;
    const auto until = boost::posix_time::microsec_clock::universal_time()
                     + boost::posix_time::milliseconds(timeoutMs);
    if (!mq_.timed_receive(buf.data(), buf.size(), size, priority, until))
        return false;

    msg->assign(buf.data(), size);
    return true;
}

bool IpcMsgQueue::receive(std::string* msg)
{
    if (!msg) 
        return false;

    std::vector<char> buf(mq_.get_max_msg_size());
    bg_message_queue::size_type sz = 0;
    unsigned prio = 0;
    
    mq_.receive(buf.data(), buf.size(), sz, prio);
    msg->assign(buf.data(), sz);

    return true;
}

// ---------------------------------------------------------------------------
// IpcMsgQueueHelper implementation

std::unique_ptr<IpcMsgQueue> IpcMsgQueueHelper::open(const std::string& name)
{
    auto mq = std::make_unique<IpcMsgQueue>(name.c_str());
    return mq;
}

std::unique_ptr<IpcMsgQueue> IpcMsgQueueHelper::openOrCreate(const std::string& name, int maxNumMsg, int maxMsgSize)
{
    auto mq = std::make_unique<IpcMsgQueue>(name.c_str(), maxNumMsg, maxMsgSize);
    return mq;
}

void IpcMsgQueueHelper::remove(const std::string& name)
{
    bg_message_queue::remove(name.c_str());
}

namespace {

std::string nextMsgId()
{
    static std::atomic<unsigned long long> nextId{0};
    const unsigned long long id = nextId.fetch_add(1, std::memory_order_relaxed) + 1;
    return std::to_string(id);
}

} // namespace

std::string IpcMsgQueueHelper::next_msg_id()
{
    return nextMsgId();
}

std::string IpcMsgQueueHelper::build_msg(const std::string& evt, const std::vector<std::pair<std::string, std::string>>& kv) 
{
    return build_msg(evt, nextMsgId(), kv);
}

std::string IpcMsgQueueHelper::build_msg(const std::string& evt, const std::string& msg_id,
                                         const std::vector<std::pair<std::string, std::string>>& kv)
{
    std::string s = evt;
    s += ";id=";
    s += msg_id.empty() ? nextMsgId() : msg_id;
    for (const auto& p : kv) {
        s += ';';
        s += p.first;
        s += '=';
        s += p.second;
    }
    return s;
}

std::map<std::string, std::string> IpcMsgQueueHelper::parse_msg(const std::string& m) {
    std::map<std::string, std::string> out;
    size_t pos = 0;
    bool first = true;
    while (pos <= m.size()) {
        const size_t semi = m.find(';', pos);
        const std::string tok =
            (semi == std::string::npos) ? m.substr(pos) : m.substr(pos, semi - pos);
        if (!tok.empty()) {
            const size_t eq = tok.find('=');
            if (eq == std::string::npos) {
                if (first) out["evt"] = tok;
            } else {
                out[tok.substr(0, eq)] = tok.substr(eq + 1);
            }
        }
        if (semi == std::string::npos) break;
        pos = semi + 1;
        first = false;
    }
    return out;
}
