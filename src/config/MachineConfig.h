#pragma once

namespace cell {

struct MachineConfig {
    double conveyor_index_time_s = 1.2;
    double clamp_extend_time_s = 0.5;
    double clamp_retract_time_s = 0.5;
    double process_time_s = 2.5;
    double inspection_time_s = 0.4;
    double exit_time_s = 1.0;
    double reject_actuation_time_s = 0.4;

    double part_index_timeout_s = 2.0;
    double clamp_close_timeout_s = 2.0;
    double clamp_open_timeout_s = 2.0;
    double process_timeout_s = 4.0;
    double inspection_timeout_s = 1.5;
    double exit_timeout_s = 2.5;

    double defect_probability = 0.05;
    double simulation_speed = 1.0;
    int reject_bin_capacity = 8;
};

}  // namespace cell
