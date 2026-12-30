#ifndef NC_MOD_RENDER_H
#define NC_MOD_RENDER_H
#include "nc_shared.h"

nc_vec_i64 nc_fn_make_framebuffer(int64_t width, int64_t height);
nc_struct_FrameOut nc_fn_render_frame(nc_vec_i64 fb_in, nc_vec_i64 px, nc_vec_i64 py, nc_vec_i64 energy, int64_t n, int64_t width, int64_t height, int64_t step_idx);

#endif /* NC_MOD_RENDER_H */
