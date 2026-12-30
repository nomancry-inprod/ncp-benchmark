#include "nc_shared.h"
#include "rng.h"
#include "render.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wparentheses-equality"
#endif
nc_vec_i64 nc_fn_make_framebuffer(int64_t width, int64_t height) {
    nc_frame_push("make_framebuffer", "main.nc", 10);
    int64_t total = nc_i64_mul(width, height);
    nc_vec_i64 __nc_vlit_28 = nc_vec_i64_new();
    nc_vec_i64 fb = __nc_vlit_28;
    int64_t i = ((int64_t)0LL);
    while ((i < total)) {
        fb = nc_vec_i64_push(fb, ((int64_t)0LL));
        i = (i + ((int64_t)1LL));
    }
    {
        nc_vec_i64 __nc_ret = fb;
        nc_frame_pop();
        return __nc_ret;
    }
    nc_vec_i64_dec(fb);
    nc_frame_pop();
}

nc_struct_FrameOut nc_fn_render_frame(nc_vec_i64 fb_in, nc_vec_i64 px, nc_vec_i64 py, nc_vec_i64 energy, int64_t n, int64_t width, int64_t height, int64_t step_idx) {
    nc_frame_push("render_frame", "main.nc", 21);
    nc_vec_i64 fb = nc_vec_i64_inc(fb_in);
    int64_t y = ((int64_t)0LL);
    while ((y < height)) {
        int64_t row_off = nc_i64_mul(y, width);
        int64_t x = ((int64_t)0LL);
        while ((x < width)) {
            int64_t __nc_slot_idx_29 = nc_i64_add(row_off, x);
            int64_t __nc_elem_new_30 = (nc_i64_add(nc_i64_add(nc_i64_mul(x, ((int64_t)3LL)), nc_i64_mul(y, ((int64_t)5LL))), step_idx) & ((int64_t)255LL));
            int64_t* __nc_slot_31 = nc_vec_i64_slot(&(fb), __nc_slot_idx_29);
            (*__nc_slot_31) = __nc_elem_new_30;
            x = (x + ((int64_t)1LL));
        }
        y = (y + ((int64_t)1LL));
    }
    int64_t i = ((int64_t)0LL);
    while ((i < n)) {
        int64_t cx = (nc_vec_i64_at(px, i) / ((int64_t)4096LL));
        int64_t cy = (nc_vec_i64_at(py, i) / ((int64_t)4096LL));
        int64_t color = (nc_i64_add((nc_vec_i64_at(energy, i) / ((int64_t)64LL)), nc_i64_mul(i, ((int64_t)7LL))) & ((int64_t)255LL));
        int64_t dy = (-(((int64_t)2LL)));
        while ((dy <= ((int64_t)2LL))) {
            int64_t py_pix = (cy + dy);
            if (((py_pix >= ((int64_t)0LL)) && (py_pix < height))) {
                int64_t row = nc_i64_mul(py_pix, width);
                int64_t dx = (-(((int64_t)2LL)));
                while ((dx <= ((int64_t)2LL))) {
                    if ((((dx * dx) + (dy * dy)) <= ((int64_t)5LL))) {
                        int64_t px_pix = (cx + dx);
                        if (((px_pix >= ((int64_t)0LL)) && (px_pix < width))) {
                            int64_t idx = nc_i64_add(row, px_pix);
                            int64_t __nc_slot_idx_32 = idx;
                            int64_t __nc_elem_new_33 = (nc_i64_add(nc_vec_i64_at(fb, idx), color) & ((int64_t)65535LL));
                            int64_t* __nc_slot_34 = nc_vec_i64_slot(&(fb), __nc_slot_idx_32);
                            (*__nc_slot_34) = __nc_elem_new_33;
                        }
                    }
                    dx = (dx + ((int64_t)1LL));
                }
            }
            dy = (dy + ((int64_t)1LL));
        }
        i = (i + ((int64_t)1LL));
    }
    int64_t total = nc_i64_mul(width, height);
    int64_t h = (((int64_t)1469598103LL) & ((int64_t)2147483647LL));
    int64_t k = ((int64_t)0LL);
    while ((k < total)) {
        h = nc_fn_mix_hash(h, nc_vec_i64_at(fb, k));
        k = (k + ((int64_t)1LL));
    }
    {
        nc_struct_FrameOut __nc_ret = ((nc_struct_FrameOut){ .fb = nc_vec_i64_inc(fb), .hash = h });
        nc_vec_i64_dec(fb);
        nc_frame_pop();
        return __nc_ret;
    }
    nc_vec_i64_dec(fb);
    nc_frame_pop();
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

