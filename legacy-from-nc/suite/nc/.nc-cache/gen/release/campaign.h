#ifndef NC_MOD_CAMPAIGN_H
#define NC_MOD_CAMPAIGN_H
#include "nc_shared.h"

int64_t nc_fn_run_campaign(int64_t seed_id, int64_t n_entities, int64_t steps);
int64_t nc_fn_run_five_campaigns(int64_t n_entities, int64_t steps);

#endif /* NC_MOD_CAMPAIGN_H */
