#pragma once

#include <string>

struct SimParams {
    int node_nm          = 14;    // process node (nm) used by the model
    double delay_coef    = 12.0;  // base delay coefficient (ns)
    double delay_exp     = 1.15;  // delay process-node exponent
    double delay_netlist = 0.01;  // per netlist char delay (ns)
    double power_coef    = 6.0;   // base power coefficient (mW)
    double power_exp     = 1.75;  // power process-node exponent
    double power_poly    = 0.002; // per polygon area power (mW / um^2)
    double area_coef     = 90.0;  // base area coefficient (um^2)
    double area_exp      = 2.0;   // area process-node exponent
    double factor        = 1.0;   // version factor (lib default = SIMLIB_FACTOR)
};

struct SimLibInfo {
    std::string name;     
    std::string version;  
};


struct SimOutcome {
    bool ok;        
    char msg[256];   
};
