#pragma once

#include <ostream>

#include <toolkit/lkGLog.h>

#include "geo.h"

inline std::ostream& operator<<(std::ostream& os, const SimPoint& p)
{
    return os << '(' << p.x() << ',' << p.y() << ')';
}

inline std::ostream& operator<<(std::ostream& os, const SimBox& b)
{
    return os << "[" << b.min_corner() << ", " << b.max_corner() << "]";
}