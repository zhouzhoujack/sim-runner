#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "geo.h"
#include "simlib_params.h"


inline void putPayloadU32(std::string* s, uint32_t v) {
    s->append(reinterpret_cast<const char*>(&v), sizeof(v));
}

inline bool getPayloadU32(const std::string& b, size_t* pos, uint32_t* v) {
    if (*pos + sizeof(uint32_t) > b.size()) return false;
    std::memcpy(v, b.data() + *pos, sizeof(uint32_t));
    *pos += sizeof(uint32_t);
    return true;
}

inline bool getPayloadDouble(const std::string& b, size_t* pos, double* v) {
    if (*pos + sizeof(double) > b.size()) return false;
    std::memcpy(v, b.data() + *pos, sizeof(double));
    *pos += sizeof(double);
    return true;
}

// Encode netlist + polygon into a byte payload for shared memory.
inline std::string encodePayload(const std::string& netlist,
                                 const std::vector<SimPoint>& polygon) {
    constexpr uint32_t kMagic = 0x5041594Cu;  // "PAYL"
    std::string out;
    out.reserve(12 + netlist.size() + 4 + polygon.size() * sizeof(SimPoint));
    putPayloadU32(&out, kMagic);
    putPayloadU32(&out, 1u);  // version
    putPayloadU32(&out, static_cast<uint32_t>(netlist.size()));
    out.append(netlist);
    putPayloadU32(&out, static_cast<uint32_t>(polygon.size()));
    for (const SimPoint& p : polygon) {
        const double x = p.x();
        const double y = p.y();
        out.append(reinterpret_cast<const char*>(&x), sizeof(x));
        out.append(reinterpret_cast<const char*>(&y), sizeof(y));
    }
    return out;
}

// Decode a shared-memory payload back into netlist + polygon. True on success.
inline bool decodePayload(const std::string& b, std::string* netlist,
                          std::vector<SimPoint>* polygon) {
    constexpr uint32_t kMagic = 0x5041594Cu;  // "PAYL"
    size_t pos = 0;
    auto getU32 = [&b, &pos](uint32_t* v) -> bool {
        if (pos + sizeof(uint32_t) > b.size()) return false;
        std::memcpy(v, b.data() + pos, sizeof(uint32_t));
        pos += sizeof(uint32_t);
        return true;
    };

    uint32_t magic = 0;
    uint32_t ver = 0;
    uint32_t nlen = 0;
    uint32_t pc = 0;
    if (!getU32(&magic) || magic != kMagic) return false;
    if (!getU32(&ver)) return false;
    if (!getU32(&nlen)) return false;
    if (pos + nlen > b.size()) return false;
    if (netlist) netlist->assign(b.data() + pos, nlen);
    pos += nlen;
    if (!getU32(&pc)) return false;
    if (pos + static_cast<size_t>(pc) * sizeof(SimPoint) > b.size()) return false;
    if (polygon) {
        polygon->clear();
        polygon->reserve(pc);
        for (uint32_t i = 0; i < pc; ++i) {
            double x = 0.0, y = 0.0;
            std::memcpy(&x, b.data() + pos, sizeof(x)); pos += sizeof(x);
            std::memcpy(&y, b.data() + pos, sizeof(y)); pos += sizeof(y);
            polygon->push_back(SimPoint(x, y));
        }
    }
    return true;
}

// ----------------------------------------------------------------------------
// Model-parameter payload (SimParams), exchanged through shared memory.
// Binary layout (native endianness):
//   uint32 magic   = 0x5041524D ("PARM")
//   uint32 version = 2
//   int32  node_nm
//   double[9]       remaining SimParams fields (declaration order)
// ----------------------------------------------------------------------------

// Encode SimParams into a byte payload for shared memory.
inline std::string encodeParams(const SimParams& p) {
    constexpr uint32_t kMagic = 0x5041524Du;  // "PARM"
    std::string out;
    out.reserve(8 + 4 + 9 * sizeof(double));
    putPayloadU32(&out, kMagic);
    putPayloadU32(&out, 2u);  // version
    putPayloadU32(&out, static_cast<uint32_t>(p.node_nm));
    auto putD = [&out](double v) { out.append(reinterpret_cast<const char*>(&v), sizeof(v)); };
    putD(p.delay_coef);
    putD(p.delay_exp);
    putD(p.delay_netlist);
    putD(p.power_coef);
    putD(p.power_exp);
    putD(p.power_poly);
    putD(p.area_coef);
    putD(p.area_exp);
    putD(p.factor);
    return out;
}

// Decode a shared-memory payload back into SimParams. True on success.
inline bool decodeParams(const std::string& b, SimParams* p) {
    constexpr uint32_t kMagic = 0x5041524Du;  // "PARM"
    if (!p) return false;
    size_t pos = 0;
    uint32_t magic = 0;
    uint32_t ver = 0;
    constexpr uint32_t kVersion = 2u;
    if (!getPayloadU32(b, &pos, &magic) || magic != kMagic) return false;
    if (!getPayloadU32(b, &pos, &ver) || ver != kVersion) return false;
    uint32_t node = 0;
    if (!getPayloadU32(b, &pos, &node)) return false;
    p->node_nm = static_cast<int>(node);
    auto getD = [&b, &pos](double* v) { return getPayloadDouble(b, &pos, v); };
    if (!getD(&p->delay_coef) || !getD(&p->delay_exp) || !getD(&p->delay_netlist)) return false;
    if (!getD(&p->power_coef) || !getD(&p->power_exp) || !getD(&p->power_poly)) return false;
    if (!getD(&p->area_coef) || !getD(&p->area_exp) || !getD(&p->factor)) return false;
    return true;
}

// ----------------------------------------------------------------------------
// Layout-pattern payload (LayoutPolysMap), exchanged through shared memory.
// Binary layout (native endianness):
//   uint32 magic    = 0x4C504F4C ("LPOL")
//   uint32 version  = 1
//   uint32 layer_cnt
//   per layer:
//     uint32 layer
//     uint32 dt_cnt
//     per datatype:
//       uint32 dt
//       uint32 poly_cnt
//       per polygon:
//         uint32 ring_cnt          (outer ring + holes)
//         per ring (outer first, then holes in stored order):
//           uint32 pt_cnt
//           per point: double x, double y
// ----------------------------------------------------------------------------

// Encode the full layout pattern into a byte payload for shared memory.
inline std::string encodeLayoutPolys(const LayoutPolysMap& polys) {
    constexpr uint32_t kMagic = 0x4C504F4Cu;  // "LPOL"
    std::string out;
    putPayloadU32(&out, kMagic);
    putPayloadU32(&out, 1u);  // version
    putPayloadU32(&out, static_cast<uint32_t>(polys.size()));

    auto putPts = [&out](const auto& pts) {
        putPayloadU32(&out, static_cast<uint32_t>(pts.size()));
        for (const auto& p : pts) {
            const double x = p.x();
            const double y = p.y();
            out.append(reinterpret_cast<const char*>(&x), sizeof(x));
            out.append(reinterpret_cast<const char*>(&y), sizeof(y));
        }
    };

    for (const auto& layerIt : polys) {
        putPayloadU32(&out, layerIt.first);
        const auto& dtMap = layerIt.second;
        putPayloadU32(&out, static_cast<uint32_t>(dtMap.size()));
        for (const auto& dtIt : dtMap) {
            putPayloadU32(&out, dtIt.first);
            const SimPolygons& polyVec = dtIt.second;
            putPayloadU32(&out, static_cast<uint32_t>(polyVec.size()));
            for (const SimPolygon& poly : polyVec) {
                putPayloadU32(&out, static_cast<uint32_t>(1 + poly.inners().size()));
                putPts(poly.outer());
                for (const auto& hole : poly.inners())
                    putPts(hole);
            }
        }
    }
    return out;
}

// Decode a shared-memory payload back into a LayoutPolysMap. True on success.
inline bool decodeLayoutPolys(const std::string& b, LayoutPolysMap* polys) {
    constexpr uint32_t kMagic = 0x4C504F4Cu;  // "LPOL"
    if (!polys) return false;
    polys->clear();
    size_t pos = 0;
    uint32_t magic = 0, ver = 0;
    constexpr uint32_t kVersion = 1u;
    if (!getPayloadU32(b, &pos, &magic) || magic != kMagic) return false;
    if (!getPayloadU32(b, &pos, &ver) || ver != kVersion) return false;

    auto getU32 = [&b, &pos](uint32_t* v) { return getPayloadU32(b, &pos, v); };
    auto getPts = [&b, &pos](auto* pts) -> bool {
        uint32_t n = 0;
        if (!getPayloadU32(b, &pos, &n)) return false;
        pts->reserve(n);
        for (uint32_t i = 0; i < n; ++i) {
            double x = 0.0, y = 0.0;
            if (!getPayloadDouble(b, &pos, &x)) return false;
            if (!getPayloadDouble(b, &pos, &y)) return false;
            pts->push_back(SimPoint(x, y));
        }
        return true;
    };

    uint32_t layerCnt = 0;
    if (!getU32(&layerCnt)) return false;
    for (uint32_t li = 0; li < layerCnt; ++li) {
        uint32_t layer = 0, dtCnt = 0;
        if (!getU32(&layer) || !getU32(&dtCnt)) return false;
        auto& dtMap = (*polys)[layer];
        for (uint32_t di = 0; di < dtCnt; ++di) {
            uint32_t dt = 0, polyCnt = 0;
            if (!getU32(&dt) || !getU32(&polyCnt)) return false;
            SimPolygons& polyVec = dtMap[dt];
            polyVec.reserve(polyCnt);
            for (uint32_t pi = 0; pi < polyCnt; ++pi) {
                uint32_t ringCnt = 0;
                if (!getU32(&ringCnt)) return false;
                SimPolygon poly;
                for (uint32_t ri = 0; ri < ringCnt; ++ri) {
                    if (ri == 0) {
                        if (!getPts(&poly.outer())) return false;
                    } else {
                        poly.inners().resize(poly.inners().size() + 1);
                        if (!getPts(&poly.inners().back())) return false;
                    }
                }
                polyVec.push_back(std::move(poly));
            }
        }
    }
    return true;
}

// ----------------------------------------------------------------------------
// Simulation-result payload codecs (shared-memory exchange between engine and
// worker when pulling computed results back out of the sim lib).
// ----------------------------------------------------------------------------

// -- std::vector<double> payload (e.g. intensity values) ----------------------
//   uint32 magic = 0x44424C53 ("DBLS"), uint32 n, double[n]
inline std::string encodeDoubles(const std::vector<double>& v) {
    constexpr uint32_t kMagic = 0x44424C53u;  // "DBLS"
    std::string out;
    putPayloadU32(&out, kMagic);
    putPayloadU32(&out, static_cast<uint32_t>(v.size()));
    for (double d : v)
        out.append(reinterpret_cast<const char*>(&d), sizeof(d));
    return out;
}

inline bool decodeDoubles(const std::string& b, std::vector<double>* v) {
    constexpr uint32_t kMagic = 0x44424C53u;  // "DBLS"
    if (!v) return false;
    v->clear();
    size_t pos = 0;
    uint32_t magic = 0, n = 0;
    if (!getPayloadU32(b, &pos, &magic) || magic != kMagic) return false;
    if (!getPayloadU32(b, &pos, &n)) return false;
    if (pos + static_cast<size_t>(n) * sizeof(double) > b.size()) return false;
    v->reserve(n);
    for (uint32_t i = 0; i < n; ++i) {
        double d = 0.0;
        std::memcpy(&d, b.data() + pos, sizeof(d));
        pos += sizeof(d);
        v->push_back(d);
    }
    return true;
}

// -- sample-points payload ----------------------------------------------------
//   uint32 magic = 0x504E5453 ("PNTS"), uint32 n, then n * (double x, double y)
inline std::string encodePoints(const std::vector<SimPoint>& pts) {
    constexpr uint32_t kMagic = 0x504E5453u;  // "PNTS"
    std::string out;
    putPayloadU32(&out, kMagic);
    putPayloadU32(&out, static_cast<uint32_t>(pts.size()));
    for (const SimPoint& p : pts) {
        const double x = p.x(), y = p.y();
        out.append(reinterpret_cast<const char*>(&x), sizeof(x));
        out.append(reinterpret_cast<const char*>(&y), sizeof(y));
    }
    return out;
}

inline bool decodePoints(const std::string& b, std::vector<SimPoint>* pts) {
    constexpr uint32_t kMagic = 0x504E5453u;  // "PNTS"
    if (!pts) return false;
    pts->clear();
    size_t pos = 0;
    uint32_t magic = 0, n = 0;
    if (!getPayloadU32(b, &pos, &magic) || magic != kMagic) return false;
    if (!getPayloadU32(b, &pos, &n)) return false;
    if (pos + static_cast<size_t>(n) * sizeof(SimPoint) > b.size()) return false;
    pts->reserve(n);
    for (uint32_t i = 0; i < n; ++i) {
        double x = 0.0, y = 0.0;
        std::memcpy(&x, b.data() + pos, sizeof(x));
        pos += sizeof(x);
        std::memcpy(&y, b.data() + pos, sizeof(y));
        pos += sizeof(y);
        pts->push_back(SimPoint(x, y));
    }
    return true;
}

// -- slice payload: intensity line-scan + status flags -------------------------
//   uint32 magic = 0x534C4943 ("SLIC"), uint32 n, double[n] ils, uint8[n] status
inline std::string encodeSliceResult(const std::vector<double>& ils, const std::vector<bool>& status) {
    constexpr uint32_t kMagic = 0x534C4943u;  // "SLIC"
    const uint32_t n = static_cast<uint32_t>(ils.size());
    std::string out;
    putPayloadU32(&out, kMagic);
    putPayloadU32(&out, n);
    for (double d : ils)
        out.append(reinterpret_cast<const char*>(&d), sizeof(d));
    for (size_t i = 0; i < ils.size(); ++i) {
        const unsigned char s = (i < status.size() && status[i]) ? 1u : 0u;
        out.append(reinterpret_cast<const char*>(&s), sizeof(s));
    }
    return out;
}

inline bool decodeSliceResult(const std::string& b, std::vector<double>* ils, std::vector<bool>* status) {
    constexpr uint32_t kMagic = 0x534C4943u;  // "SLIC"
    if (!ils || !status) return false;
    ils->clear();
    status->clear();
    size_t pos = 0;
    uint32_t magic = 0, n = 0;
    if (!getPayloadU32(b, &pos, &magic) || magic != kMagic) return false;
    if (!getPayloadU32(b, &pos, &n)) return false;
    if (pos + static_cast<size_t>(n) * (sizeof(double) + 1) > b.size()) return false;
    ils->reserve(n);
    for (uint32_t i = 0; i < n; ++i) {
        double d = 0.0;
        std::memcpy(&d, b.data() + pos, sizeof(d));
        pos += sizeof(d);
        ils->push_back(d);
    }
    for (uint32_t i = 0; i < n; ++i) {
        const unsigned char s = static_cast<unsigned char>(b.data()[pos]);
        ++pos;
        status->push_back(s != 0u);
    }
    return true;
}

// -- polygon-list payload (e.g. contour polygons) -----------------------------
//   uint32 magic = 0x504F4C53 ("POLS"), uint32 poly_cnt;
//   per polygon: uint32 ring_cnt; per ring (outer first, then holes):
//     uint32 pt_cnt; per point: double x, double y
inline std::string encodePolygons(const SimPolygons& polys) {
    constexpr uint32_t kMagic = 0x504F4C53u;  // "POLS"
    std::string out;
    putPayloadU32(&out, kMagic);
    putPayloadU32(&out, static_cast<uint32_t>(polys.size()));

    auto putPts = [&out](const auto& pts) {
        putPayloadU32(&out, static_cast<uint32_t>(pts.size()));
        for (const auto& p : pts) {
            const double x = p.x(), y = p.y();
            out.append(reinterpret_cast<const char*>(&x), sizeof(x));
            out.append(reinterpret_cast<const char*>(&y), sizeof(y));
        }
    };

    for (const SimPolygon& poly : polys) {
        putPayloadU32(&out, static_cast<uint32_t>(1 + poly.inners().size()));
        putPts(poly.outer());
        for (const auto& hole : poly.inners())
            putPts(hole);
    }
    return out;
}

inline bool decodePolygons(const std::string& b, SimPolygons* polys) {
    constexpr uint32_t kMagic = 0x504F4C53u;  // "POLS"
    if (!polys) return false;
    polys->clear();
    size_t pos = 0;
    uint32_t magic = 0, polyCnt = 0;
    if (!getPayloadU32(b, &pos, &magic) || magic != kMagic) return false;
    if (!getPayloadU32(b, &pos, &polyCnt)) return false;

    auto getPts = [&b, &pos](auto* pts) -> bool {
        uint32_t n = 0;
        if (!getPayloadU32(b, &pos, &n)) return false;
        if (pos + static_cast<size_t>(n) * sizeof(SimPoint) > b.size()) return false;
        pts->reserve(n);
        for (uint32_t i = 0; i < n; ++i) {
            double x = 0.0, y = 0.0;
            std::memcpy(&x, b.data() + pos, sizeof(x));
            pos += sizeof(x);
            std::memcpy(&y, b.data() + pos, sizeof(y));
            pos += sizeof(y);
            pts->push_back(SimPoint(x, y));
        }
        return true;
    };

    polys->reserve(polyCnt);
    for (uint32_t pi = 0; pi < polyCnt; ++pi) {
        uint32_t ringCnt = 0;
        if (!getPayloadU32(b, &pos, &ringCnt)) return false;
        SimPolygon poly;
        for (uint32_t ri = 0; ri < ringCnt; ++ri) {
            if (ri == 0) {
                if (!getPts(&poly.outer())) return false;
            } else {
                poly.inners().resize(poly.inners().size() + 1);
                if (!getPts(&poly.inners().back())) return false;
            }
        }
        polys->push_back(std::move(poly));
    }
    return true;
}
