#pragma once

#include "simlib_params.h"
#include "geo.h"

#define SIM_EXTERN_C extern "C"

SIM_EXTERN_C {

const SimLibInfo* sim_lib_info();

bool sim_lib_set_params(const SimParams* params);

bool set_dbuu(double dbuu);

bool set_sim_box(const SimBox* sim_box);

bool set_pattern(const LayoutPolysMap* pattern);

bool do_simulation();

bool get_intensity(const std::vector<double>& xVec, const std::vector<double>& yVec, std::vector<double>* rVec);

bool get_contour_polys(SimPolygons* polys);

bool get_slice_data(const std::vector<double>& pxVec, const std::vector<double>& pyVec,
                    std::vector<double>* ils, std::vector<bool>* statusVec);

void request_cancel(void);

bool get_progress(int* cur, int* total);

}
