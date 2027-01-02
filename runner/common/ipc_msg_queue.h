#pragma once

#include <memory>
#include <string>
#include <vector>
#include <map>
#include <boost/interprocess/ipc/message_queue.hpp>

class IpcMsgQueueImpl;

using bg_message_queue = boost::interprocess::message_queue;

constexpr int kQueueCount = 128;    // max messages per queue
constexpr int kMaxMsgSize = 4096;   // max bytes per message

inline std::string resQueueName(const std::string& worker) 
{
    return "sim_res_" + worker;
}

inline std::string cmdQueueName(const std::string& worker) {
    return "sim_cmd_" + worker;
}

inline std::string shmNameOf(const std::string& worker) {
    return "sim_shm_" + worker;
}

inline std::string num(double v) {
    char b[64];
    std::snprintf(b, sizeof(b), "%.3f", v);
    return b;
}

inline std::string num(int v) { return std::to_string(v); }

class IpcMsgQueue{
public:
    IpcMsgQueue(const std::string& name);
    IpcMsgQueue(const std::string& name, int maxNumMsg, int maxMsgSize);

    ~IpcMsgQueue();

    bool send(const std::string& msg, unsigned priority = 0);
    bool trySend(const std::string& msg, unsigned priority = 0);
    bool tryReceive(std::string* msg);
    bool timedReceive(std::string* msg, int timeoutMs);
    bool receive(std::string* msg);

private:
    bg_message_queue mq_;
};


class IpcMsgQueueHelper
{
public:
    static std::unique_ptr<IpcMsgQueue> open(const std::string &name);

    static std::unique_ptr<IpcMsgQueue> openOrCreate(const std::string &name, int maxNumMsg, int maxMsgSize);

    static void remove(const std::string &name);

    static std::string next_msg_id();

    static std::string build_msg(const std::string& evt, const std::vector<std::pair<std::string, std::string>>& kv = {});

    static std::string build_msg(const std::string& evt, const std::string& msg_id,
                                 const std::vector<std::pair<std::string, std::string>>& kv = {});

    static std::map<std::string, std::string> parse_msg(const std::string& m);

};
