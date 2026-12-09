#pragma once

#include <string>
#include <unistd.h>

inline std::string appDir()
{
    char buf[4096];
    const ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return ".";
    buf[n] = '\0';
    const std::string p(buf);
    const size_t pos = p.find_last_of('/');
    return pos == std::string::npos ? "." : p.substr(0, pos);
}

// Configuration of one simulator (what / how to simulate).
struct SimConfig
{
    int nodeNm = 14;         // process node (nm)
    std::string netlist;     // netlist to run
    std::vector<SimPoint> polygon;  // layout polygon passed to the worker (may be empty)
};
