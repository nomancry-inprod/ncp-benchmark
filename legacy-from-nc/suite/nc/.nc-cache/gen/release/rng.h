#ifndef NC_MOD_RNG_H
#define NC_MOD_RNG_H
#include "nc_shared.h"

static inline int64_t nc_fn_lcg_next(int64_t state) {
    nc_frame_push("lcg_next", "main.nc", 3);
    {
        int64_t __nc_ret = (nc_i64_add(nc_i64_mul(state, ((int64_t)1103515245LL)), ((int64_t)12345LL)) & ((int64_t)2147483647LL));
        nc_frame_pop();
        return __nc_ret;
    }
    nc_frame_pop();
}

static inline int64_t nc_fn_mix_hash(int64_t h, int64_t v) {
    nc_frame_push("mix_hash", "main.nc", 7);
    {
        int64_t __nc_ret = ((nc_i64_mul(h, ((int64_t)16777619LL)) ^ (v & ((int64_t)2147483647LL))) & ((int64_t)2147483647LL));
        nc_frame_pop();
        return __nc_ret;
    }
    nc_frame_pop();
}

static inline int64_t nc_fn_clamp_i64(int64_t v, int64_t lo, int64_t hi) {
    if ((v < lo)) {
        {
            int64_t __nc_ret = lo;
            return __nc_ret;
        }
    }
    if ((v > hi)) {
        {
            int64_t __nc_ret = hi;
            return __nc_ret;
        }
    }
    {
        int64_t __nc_ret = v;
        return __nc_ret;
    }
}

static inline int64_t nc_fn_abs_i64(int64_t v) {
    nc_frame_push("abs_i64", "main.nc", 21);
    if ((v < ((int64_t)0LL))) {
        {
            int64_t __nc_ret = nc_i64_neg(v);
            nc_frame_pop();
            return __nc_ret;
        }
    }
    {
        int64_t __nc_ret = v;
        nc_frame_pop();
        return __nc_ret;
    }
    nc_frame_pop();
}


#endif /* NC_MOD_RNG_H */
