#pragma once

// C ABI exposed by the MIT-licensed gd-levelgen Geometry Dash 2.2081 simulator.
// Keep these layouts in sync with gdsim.cpp. All records use 8-byte packing.
#include <cstdint>

#pragma pack(push, 8)
struct VGSimObjectRecord {
    int32_t index, cat, type, gamemode;
    int32_t flip_x, flip_y, flipped, multi_activate, passable, free_mode, indexed, has_obb;
    int32_t t354, t345, t347, t351, t352, t353, t443, tg_ok;
    int32_t slope_dir, pad2;
    double x, y, x0, y0, x1, y1, radius, rotation, speed;
    double obb[8];
    double t51, t54, t346, t348, t349, t350, tg_x, tg_y, slope_theta;
};

struct VGSimSettingsRecord {
    int32_t start_mode, start_mini, start_upside_down, fix_gravity_bug, fix_radius_collision, pad;
    double start_speed, spawn_y, max_gameplay_y, length;
};

struct VGSimTriggerRecord {
    int32_t kind, target, spawn_triggered, easing, lock_x, enable;
    double x, dx, dy, duration, rate, mod_x, delay;
};

struct VGSimSetRecord {
    int32_t always, pad;
    double lo, hi;
};

struct VGSimStateView {
    double x, y, prev_x, prev_y, y_vel, speed, robot_boost, gravity_mod, spider_tp_time, dash_slope, time;
    double last_flip_time, last_mode_change_time, cor_min, cor_max, corridor_prev_max, pending_speed, slope_y_vel;
    double slope_angle, slope_vs, slope_enter_time;
    int64_t tick;
    int32_t mode, mini, upside_down, held, buffer, ring_held_snap, ring_buf_snap, used_normal_ring, on_ground, grounded;
    int32_t is_rising, outside_clamp, jump_released, spider_pending, is_dashing, teleported, fix_gravity_bug, dead, killer;
    int32_t oob_prev, has_corridor, free_mode, has_pending_speed, prev_top_uid, prev_bottom_uid, on_slope, was_on_slope;
    int32_t slope_ceil, slope_uid, slope_desc, slope_clamped;
    int32_t n_touched, n_activated, n_speed_log;
    int32_t touched[32];
    int32_t activated[128];
    double speed_log[3 * 64];
};

struct VGSimSearchOutput {
    int32_t passed, ticks, frontier_peak, n_inputs;
    double max_x;
};
#pragma pack(pop)

extern "C" {
int gd_abi_version();
int gd_obj_rec_size();
int gd_state_view_size();
void* gd_level_new(const VGSimObjectRecord*, int, const VGSimSettingsRecord*);
void gd_level_set_engine(void*, const VGSimTriggerRecord*, int, const int32_t*, const int32_t*,
                         const VGSimSetRecord*, int, const int32_t*, const int32_t*,
                         const int32_t*, const int32_t*);
void gd_level_free(void*);
void* gd_initial(void*);
void* gd_step(void*, void*, int);
void gd_state_free(void*);
int gd_state_view(void*, void*, VGSimStateView*);
int gd_find_path(void*, double, int, int, int, double, int, VGSimSearchOutput*, uint8_t*, int);
int gd_unsupported(void*, char*, int);
}
