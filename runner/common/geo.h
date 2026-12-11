#pragma once

#include <boost/geometry/geometries/point_xy.hpp>
#include <boost/geometry/geometries/polygon.hpp>
#include <boost/geometry/geometries/box.hpp>

#include <map>
#include <string>
#include <vector>


using SimPoint = boost::geometry::model::d2::point_xy<double>;

using SimBox   = boost::geometry::model::box<SimPoint>;

using SimPolygon = boost::geometry::model::polygon<SimPoint>;
using SimPolygons = std::vector<SimPolygon>;

using LayoutPolysMap = std::map<unsigned int, std::map<unsigned int, SimPolygons>>;

