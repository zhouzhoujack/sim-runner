#pragma once

#include <glog/logging.h>

#include <iomanip>
#include <ostream>
#include <unistd.h>

#include "geo.h"

#define LOGI LOG(INFO)
#define LOGW LOG(WARNING)
#define LOGE LOG(ERROR)
#define LOGF LOG(FATAL)

inline void MyPrefixFormatter(std::ostream& s, const google::LogMessage& m, void*)
{
    const google::LogMessageTime& t = m.time();
    s << google::GetLogSeverityName(m.severity())[0]
      << (t.year() + 1900)
      << std::setfill('0')
      << std::setw(2) << (t.month() + 1)   // tm_mon 从 0 起
      << std::setw(2) << t.day() << ' '
      << std::setw(2) << t.hour() << ':'
      << std::setw(2) << t.min() << ':'
      << std::setw(2) << t.sec() << ' '
      << getpid() << ' '
      << m.basename() << ':' << m.line() << "] ";
}

inline std::ostream& operator<<(std::ostream& os, const SimPoint& p)
{
    return os << '(' << p.x() << ',' << p.y() << ')';
}

inline std::ostream& operator<<(std::ostream& os, const SimBox& b)
{
    return os << "[" << b.min_corner() << ", " << b.max_corner() << "]";
}
