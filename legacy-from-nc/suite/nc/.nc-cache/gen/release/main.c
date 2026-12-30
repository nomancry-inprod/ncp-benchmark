#include "nc_shared.h"
#include "campaign.h"
#include "main.h"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wparentheses-equality"
#endif
int main(int argc, char** argv) {
  nc_init_args(argc, argv);
  nc_frame_push("main", "main.nc", 5);
    int64_t n_entities = ((int64_t)192LL);
    int64_t steps_per_campaign = ((int64_t)240LL);
    int64_t checksum = nc_fn_run_five_campaigns(n_entities, steps_per_campaign);
    nc_str __nc_stmp_37 = nc_i64_to_str(checksum);
    { nc_str __nc_ptmp_38 = nc_str_concat("checksum=", __nc_stmp_37); nc_print(__nc_ptmp_38); nc_str_dec(__nc_ptmp_38); }
    nc_str_dec(__nc_stmp_37);
    nc_print("campaigns=5");
    nc_str __nc_stmp_39 = nc_i64_to_str((((int64_t)5LL) * steps_per_campaign));
    { nc_str __nc_ptmp_40 = nc_str_concat("steps=", __nc_stmp_39); nc_print(__nc_ptmp_40); nc_str_dec(__nc_ptmp_40); }
    nc_str_dec(__nc_stmp_39);
    nc_str __nc_stmp_41 = nc_i64_to_str((((int64_t)5LL) * steps_per_campaign));
    { nc_str __nc_ptmp_42 = nc_str_concat("frames=", __nc_stmp_41); nc_print(__nc_ptmp_42); nc_str_dec(__nc_ptmp_42); }
    nc_str_dec(__nc_stmp_41);
    {
        int __nc_ret = ((int64_t)0LL);
        nc_frame_pop();
        return __nc_ret;
    }
    nc_frame_pop();
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

