#include "nc_shared.h"
#include "rng.h"
#include "physics.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wparentheses-equality"
#endif
nc_struct_SimState nc_fn_init_entities(int64_t seed_id, int64_t n) {
    nc_frame_push("init_entities", "main.nc", 14);
    nc_vec_i64 __nc_vlit_1 = nc_vec_i64_new();
    nc_vec_i64 px = __nc_vlit_1;
    nc_vec_i64 __nc_vlit_2 = nc_vec_i64_new();
    nc_vec_i64 py = __nc_vlit_2;
    nc_vec_i64 __nc_vlit_3 = nc_vec_i64_new();
    nc_vec_i64 vx = __nc_vlit_3;
    nc_vec_i64 __nc_vlit_4 = nc_vec_i64_new();
    nc_vec_i64 vy = __nc_vlit_4;
    nc_vec_i64 __nc_vlit_5 = nc_vec_i64_new();
    nc_vec_i64 mass = __nc_vlit_5;
    nc_vec_i64 __nc_vlit_6 = nc_vec_i64_new();
    nc_vec_i64 energy = __nc_vlit_6;
    int64_t s = nc_i64_add(((int64_t)10007LL), nc_i64_mul(seed_id, ((int64_t)7919LL)));
    int64_t i = ((int64_t)0LL);
    while ((i < n)) {
        s = nc_fn_lcg_next(s);
        int64_t x = (((s % ((int64_t)156LL)) + ((int64_t)2LL)) * ((int64_t)4096LL));
        s = nc_fn_lcg_next(s);
        int64_t y = (((s % ((int64_t)116LL)) + ((int64_t)2LL)) * ((int64_t)4096LL));
        s = nc_fn_lcg_next(s);
        int64_t dx = ((s % ((int64_t)4097LL)) - ((int64_t)2048LL));
        s = nc_fn_lcg_next(s);
        int64_t dy = ((s % ((int64_t)4097LL)) - ((int64_t)2048LL));
        s = nc_fn_lcg_next(s);
        int64_t m = ((s % ((int64_t)16LL)) + ((int64_t)4LL));
        px = nc_vec_i64_push(px, x);
        py = nc_vec_i64_push(py, y);
        vx = nc_vec_i64_push(vx, dx);
        vy = nc_vec_i64_push(vy, dy);
        mass = nc_vec_i64_push(mass, m);
        energy = nc_vec_i64_push(energy, nc_i64_add(nc_fn_abs_i64(dx), nc_fn_abs_i64(dy)));
        i = (i + ((int64_t)1LL));
    }
    {
        nc_struct_SimState __nc_ret = ((nc_struct_SimState){ .px = nc_vec_i64_inc(px), .py = nc_vec_i64_inc(py), .vx = nc_vec_i64_inc(vx), .vy = nc_vec_i64_inc(vy), .mass = nc_vec_i64_inc(mass), .energy = nc_vec_i64_inc(energy) });
        nc_vec_i64_dec(energy);
        nc_vec_i64_dec(mass);
        nc_vec_i64_dec(vy);
        nc_vec_i64_dec(vx);
        nc_vec_i64_dec(py);
        nc_vec_i64_dec(px);
        nc_frame_pop();
        return __nc_ret;
    }
    nc_vec_i64_dec(energy);
    nc_vec_i64_dec(mass);
    nc_vec_i64_dec(vy);
    nc_vec_i64_dec(vx);
    nc_vec_i64_dec(py);
    nc_vec_i64_dec(px);
    nc_frame_pop();
}

nc_struct_SimState nc_fn_step_physics(nc_struct_SimState st, int64_t n) {
    nc_frame_push("step_physics", "main.nc", 52);
    nc_vec_i64 px = nc_vec_i64_inc((st).px);
    nc_vec_i64 py = nc_vec_i64_inc((st).py);
    nc_vec_i64 vx = nc_vec_i64_inc((st).vx);
    nc_vec_i64 vy = nc_vec_i64_inc((st).vy);
    nc_vec_i64 mass = nc_vec_i64_inc((st).mass);
    nc_vec_i64 energy = nc_vec_i64_inc((st).energy);
    int64_t max_x = (((int64_t)160LL) * ((int64_t)4096LL));
    int64_t max_y = (((int64_t)120LL) * ((int64_t)4096LL));
    int64_t i = ((int64_t)0LL);
    while ((i < n)) {
        int64_t pxi = nc_vec_i64_at(px, i);
        int64_t pyi = nc_vec_i64_at(py, i);
        int64_t fx = ((int64_t)0LL);
        int64_t fy = ((int64_t)18LL);
        int64_t j = ((int64_t)0LL);
        while ((j < n)) {
            if ((j != i)) {
                int64_t dx = nc_i64_sub(nc_vec_i64_at(px, j), pxi);
                int64_t dy = nc_i64_sub(nc_vec_i64_at(py, j), pyi);
                int64_t sx = (dx / ((int64_t)16LL));
                int64_t sy = (dy / ((int64_t)16LL));
                int64_t dist2 = nc_i64_add(nc_i64_add(nc_i64_mul(sx, sx), nc_i64_mul(sy, sy)), ((int64_t)256LL));
                if ((dist2 < ((int64_t)65536LL))) {
                    int64_t f = nc_i64_div(nc_i64_mul(nc_vec_i64_at(mass, j), ((int64_t)64LL)), dist2);
                    if ((dist2 < ((int64_t)4096LL))) {
                        fx = nc_i64_sub(fx, (nc_i64_mul(dx, f) / ((int64_t)128LL)));
                        fy = nc_i64_sub(fy, (nc_i64_mul(dy, f) / ((int64_t)128LL)));
                    } else {
                        fx = nc_i64_add(fx, (nc_i64_mul(dx, f) / ((int64_t)256LL)));
                        fy = nc_i64_add(fy, (nc_i64_mul(dy, f) / ((int64_t)256LL)));
                    }
                }
            }
            j = (j + ((int64_t)1LL));
        }
        fx = nc_fn_clamp_i64(fx, (-(((int64_t)8192LL))), ((int64_t)8192LL));
        fy = nc_fn_clamp_i64(fy, (-(((int64_t)8192LL))), ((int64_t)8192LL));
        int64_t nvx = nc_i64_add(nc_i64_sub(nc_vec_i64_at(vx, i), (nc_vec_i64_at(vx, i) / ((int64_t)64LL))), (fx / ((int64_t)16LL)));
        int64_t nvy = nc_i64_add(nc_i64_sub(nc_vec_i64_at(vy, i), (nc_vec_i64_at(vy, i) / ((int64_t)64LL))), (fy / ((int64_t)16LL)));
        int64_t __nc_slot_idx_7 = i;
        int64_t __nc_elem_new_8 = nc_fn_clamp_i64(nvx, (-(((int64_t)32768LL))), ((int64_t)32768LL));
        int64_t* __nc_slot_9 = nc_vec_i64_slot(&(vx), __nc_slot_idx_7);
        (*__nc_slot_9) = __nc_elem_new_8;
        int64_t __nc_slot_idx_10 = i;
        int64_t __nc_elem_new_11 = nc_fn_clamp_i64(nvy, (-(((int64_t)32768LL))), ((int64_t)32768LL));
        int64_t* __nc_slot_12 = nc_vec_i64_slot(&(vy), __nc_slot_idx_10);
        (*__nc_slot_12) = __nc_elem_new_11;
        i = (i + ((int64_t)1LL));
    }
    int64_t k = ((int64_t)0LL);
    while ((k < n)) {
        int64_t nx = nc_i64_add(nc_vec_i64_at(px, k), nc_vec_i64_at(vx, k));
        int64_t ny = nc_i64_add(nc_vec_i64_at(py, k), nc_vec_i64_at(vy, k));
        int64_t cur_vx = nc_vec_i64_at(vx, k);
        int64_t cur_vy = nc_vec_i64_at(vy, k);
        if ((nx < ((int64_t)0LL))) {
            nx = ((int64_t)0LL);
            cur_vx = (nc_i64_neg(nc_i64_mul(cur_vx, ((int64_t)7LL))) / ((int64_t)8LL));
        } else {
            if ((nx >= max_x)) {
                nx = (max_x - ((int64_t)1LL));
                cur_vx = (nc_i64_neg(nc_i64_mul(cur_vx, ((int64_t)7LL))) / ((int64_t)8LL));
            }
        }
        if ((ny < ((int64_t)0LL))) {
            ny = ((int64_t)0LL);
            cur_vy = (nc_i64_neg(nc_i64_mul(cur_vy, ((int64_t)7LL))) / ((int64_t)8LL));
        } else {
            if ((ny >= max_y)) {
                ny = (max_y - ((int64_t)1LL));
                cur_vy = (nc_i64_neg(nc_i64_mul(cur_vy, ((int64_t)7LL))) / ((int64_t)8LL));
            }
        }
        int64_t __nc_slot_idx_13 = k;
        int64_t __nc_elem_new_14 = nx;
        int64_t* __nc_slot_15 = nc_vec_i64_slot(&(px), __nc_slot_idx_13);
        (*__nc_slot_15) = __nc_elem_new_14;
        int64_t __nc_slot_idx_16 = k;
        int64_t __nc_elem_new_17 = ny;
        int64_t* __nc_slot_18 = nc_vec_i64_slot(&(py), __nc_slot_idx_16);
        (*__nc_slot_18) = __nc_elem_new_17;
        int64_t __nc_slot_idx_19 = k;
        int64_t __nc_elem_new_20 = cur_vx;
        int64_t* __nc_slot_21 = nc_vec_i64_slot(&(vx), __nc_slot_idx_19);
        (*__nc_slot_21) = __nc_elem_new_20;
        int64_t __nc_slot_idx_22 = k;
        int64_t __nc_elem_new_23 = cur_vy;
        int64_t* __nc_slot_24 = nc_vec_i64_slot(&(vy), __nc_slot_idx_22);
        (*__nc_slot_24) = __nc_elem_new_23;
        int64_t __nc_slot_idx_25 = k;
        int64_t __nc_elem_new_26 = nc_i64_add(nc_fn_abs_i64(cur_vx), nc_fn_abs_i64(cur_vy));
        int64_t* __nc_slot_27 = nc_vec_i64_slot(&(energy), __nc_slot_idx_25);
        (*__nc_slot_27) = __nc_elem_new_26;
        k = (k + ((int64_t)1LL));
    }
    {
        nc_struct_SimState __nc_ret = ((nc_struct_SimState){ .px = nc_vec_i64_inc(px), .py = nc_vec_i64_inc(py), .vx = nc_vec_i64_inc(vx), .vy = nc_vec_i64_inc(vy), .mass = nc_vec_i64_inc(mass), .energy = nc_vec_i64_inc(energy) });
        nc_vec_i64_dec(energy);
        nc_vec_i64_dec(mass);
        nc_vec_i64_dec(vy);
        nc_vec_i64_dec(vx);
        nc_vec_i64_dec(py);
        nc_vec_i64_dec(px);
        nc_frame_pop();
        return __nc_ret;
    }
    nc_vec_i64_dec(energy);
    nc_vec_i64_dec(mass);
    nc_vec_i64_dec(vy);
    nc_vec_i64_dec(vx);
    nc_vec_i64_dec(py);
    nc_vec_i64_dec(px);
    nc_frame_pop();
}

int64_t nc_fn_hash_sim_state(nc_vec_i64 restrict px, nc_vec_i64 restrict py, nc_vec_i64 restrict energy, int64_t n) {
    nc_frame_push("hash_sim_state", "main.nc", 140);
    int64_t h = (((int64_t)2166136261LL) & ((int64_t)2147483647LL));
    int64_t i = ((int64_t)0LL);
    while ((i < n)) {
        h = nc_fn_mix_hash(h, nc_vec_i64_at(px, i));
        h = nc_fn_mix_hash(h, nc_vec_i64_at(py, i));
        h = nc_fn_mix_hash(h, nc_vec_i64_at(energy, i));
        i = (i + ((int64_t)1LL));
    }
    {
        int64_t __nc_ret = h;
        nc_frame_pop();
        return __nc_ret;
    }
    nc_frame_pop();
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

