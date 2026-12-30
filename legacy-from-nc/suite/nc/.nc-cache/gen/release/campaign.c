#include "nc_shared.h"
#include "rng.h"
#include "physics.h"
#include "render.h"
#include "campaign.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wparentheses-equality"
#endif
int64_t nc_fn_run_campaign(int64_t seed_id, int64_t n_entities, int64_t steps) {
    nc_frame_push("run_campaign", "main.nc", 7);
    int64_t width = ((int64_t)160LL);
    int64_t height = ((int64_t)120LL);
    nc_struct_SimState st = nc_fn_init_entities(seed_id, n_entities);
    nc_vec_i64 fb = nc_fn_make_framebuffer(width, height);
    int64_t h = (((int64_t)373592855LL) & ((int64_t)2147483647LL));
    int64_t s = ((int64_t)0LL);
    while ((s < steps)) {
        { nc_struct_SimState __nc_next_rc_35 = nc_fn_step_physics(st, n_entities); nc_struct_SimState_dec(st); st = __nc_next_rc_35; }
        nc_struct_FrameOut frame = nc_fn_render_frame(fb, (st).px, (st).py, (st).energy, n_entities, width, height, s);
        { nc_vec_i64 __nc_next_rc_36 = nc_vec_i64_inc((frame).fb); nc_vec_i64_dec(fb); fb = __nc_next_rc_36; }
        h = nc_fn_mix_hash(h, (frame).hash);
        s = (s + ((int64_t)1LL));
        nc_struct_FrameOut_dec(frame);
    }
    int64_t final_sim = nc_fn_hash_sim_state((st).px, (st).py, (st).energy, n_entities);
    h = nc_fn_mix_hash(h, final_sim);
    {
        int64_t __nc_ret = h;
        nc_vec_i64_dec(fb);
        nc_struct_SimState_dec(st);
        nc_frame_pop();
        return __nc_ret;
    }
    nc_vec_i64_dec(fb);
    nc_struct_SimState_dec(st);
    nc_frame_pop();
}

int64_t nc_fn_run_five_campaigns(int64_t n_entities, int64_t steps) {
    nc_frame_push("run_five_campaigns", "main.nc", 28);
    int64_t total_hash = ((int64_t)987654321LL);
    int64_t c = ((int64_t)0LL);
    while ((c < ((int64_t)5LL))) {
        int64_t ch = nc_fn_run_campaign(c, n_entities, steps);
        total_hash = nc_fn_mix_hash(total_hash, ch);
        c = (c + ((int64_t)1LL));
    }
    {
        int64_t __nc_ret = total_hash;
        nc_frame_pop();
        return __nc_ret;
    }
    nc_frame_pop();
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

