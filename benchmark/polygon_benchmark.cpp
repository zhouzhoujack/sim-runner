#include "ipc_shm.h"
#include "sim_engine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <unistd.h>

namespace {

constexpr std::size_t columns = 1000;
constexpr double pitch = 2.0;
constexpr double bytesPerMiB = 1024.0 * 1024.0;

SimPoint center(std::size_t i)
{
    return SimPoint(pitch * (i % columns) + 0.5, pitch * (i / columns) + 0.5);
}

LayoutPolysMap rectangles(std::size_t count)
{
    LayoutPolysMap layout;
    auto& first = layout[1][0];
    auto& second = layout[2][0];
    first.reserve(count / 2);
    second.reserve(count - count / 2);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto c = center(i);
        const double x = c.x() - 0.5, y = c.y() - 0.5;
        SimPolygon p;
        auto& ring = p.outer();
        ring.reserve(5);
        ring.emplace_back(x, y);
        ring.emplace_back(x, y + 1);
        ring.emplace_back(x + 1, y + 1);
        ring.emplace_back(x + 1, y);
        ring.emplace_back(x, y);
        (i < count / 2 ? first : second).push_back(std::move(p));
    }
    return layout;
}

// The 0.1.0 mock can sample an installed layout without doSimulation().
bool verify(SimEngine& engine, std::size_t count)
{
    std::vector<double> xs, ys, result;
    for (auto i : {std::size_t{0}, count / 2, count - 1})
    {
        const auto c = center(i);
        xs.push_back(c.x());
        ys.push_back(c.y());
    }
    xs.push_back(1.5); // gap between rectangles
    ys.push_back(0.5);
    return engine.getIntensity(xs, ys, &result) && result.size() == 4 &&
           result[0] == 1.0 && result[1] == 1.0 && result[2] == 1.0 &&
           std::abs(result[3]) < 1e-8;
}

void benchmark(SimEngine& engine, std::size_t count, int runs, std::ostream* csv)
{
    const auto layout = rectangles(count);
    // Measure actual wire size once, outside the timed call. Release the
    // temporary before running. setPolys still serializes on every call.
    const auto bytes = encodeLayoutPolys(layout).size();
    const auto shmSize = maxShmSize();
    if (shmSize <= IpcShm::headerBytes())
        throw std::runtime_error("invalid shm size");
    const auto capacity = shmSize - IpcShm::headerBytes();
    const auto chunks = 1 + (bytes - 1) / capacity;
    std::vector<double> times;

    for (int trial = 1; trial <= runs; ++trial)
    {
        // Ensure a stale result cannot pass the probes in the next trial.
        if (!engine.setPolys({}))
            throw std::runtime_error("failed to reset layout");

        using Clock = std::chrono::steady_clock;
        const auto start = Clock::now();
        const bool ok = engine.setPolys(layout);
        const auto stop = Clock::now();

        if (!ok || !verify(engine, count))
            throw std::runtime_error("transfer or probe failed for " + std::to_string(count) +
                                     " polygons, trial " + std::to_string(trial));

        const double ms = std::chrono::duration<double, std::milli>(stop - start).count();
        times.push_back(ms);
        const double rate = bytes / bytesPerMiB * 1000.0 / ms;
        std::cerr << count << " polygons, trial " << trial << "/" << runs
                  << " passed in " << std::fixed << std::setprecision(3) << ms << " ms\n";

        if (csv)
        {
            *csv << count << ',' << std::fixed << std::setprecision(6)
                 << bytes / bytesPerMiB << ',' << shmSize << ',' << chunks << ',' << ms << ','
                 << rate << std::endl;
            if (!*csv) 
                throw std::runtime_error("CSV write failed");
        }
    }

    std::sort(times.begin(), times.end());
    const auto mid = times.size() / 2;
    const double median = (times[mid] + times[(times.size() - 1) / 2]) / 2.0;
    
    std::cout << std::fixed << std::setprecision(3)
              << std::setw(10) << count << std::setw(12) << bytes / bytesPerMiB
              << std::setw(9) << chunks << std::setw(14) << times.front()
              << std::setw(14) << median << std::setw(14) << times.back()
              << std::setw(12) << bytes / bytesPerMiB * 1000.0 / median << std::endl;
}

} // namespace

int main(int argc, char** argv)
{
    try
    {
        if (argc > 3 || (argc > 1 && std::string(argv[1]) == "--help"))
        {
            std::cerr << "Usage: polygon_benchmark [runs=1] [results.csv]\n";
            return argc > 3 ? EXIT_FAILURE : EXIT_SUCCESS;
        }

        const std::string arg = argc > 1 ? argv[1] : "1";

        if (arg.empty() || arg.find_first_not_of("0123456789") != std::string::npos)
            throw std::invalid_argument("runs must be a positive integer");

        const int runs = std::stoi(arg);
        if (runs < 1) 
            throw std::invalid_argument("runs must be positive");

        SimEngine engine("polygon_bench_" + std::to_string(getpid()),
                        appDir() + "/../sim-libs/0.1.0/lib/libsimlib.so.0.1.0");

        if (!engine.start() || !engine.setDbuu(1000.0) ||
            !engine.setSimBox(SimBox(SimPoint(0, 0), SimPoint(2000, 2000))) ||
            !engine.setPolys(rectangles(2048)) || !verify(engine, 2048))
            throw std::runtime_error("worker setup or warm-up failed");

        const std::string csvPath =
            argc == 3 ? argv[2] : appDir() + "/polygon_transfer.csv";

        std::ofstream csv(csvPath);
        if (!csv)
            throw std::runtime_error("cannot open CSV output: " + csvPath);
            
        std::cerr << "CSV output: " << csvPath << '\n';
        csv << "polygons,payload_mib,shm_bytes,chunks,elapsed_ms,mib_per_sec\n";

        std::cout << "  polygons     MiB     chunks        min_ms     median_ms        max_ms       MiB/s\n";

        for (std::size_t count : {10000, 100000, 1000000, 10000000})
            benchmark(engine, count, runs, &csv);

        engine.shutdown();
        return EXIT_SUCCESS;
    }
    catch (const std::exception& ex)
    {
        std::cerr << "polygon_benchmark: " << ex.what() << '\n';
        return EXIT_FAILURE;
    }
}