#ifndef NC_MOD_PHYSICS_H
#define NC_MOD_PHYSICS_H
#include "nc_shared.h"

nc_struct_SimState nc_fn_init_entities(int64_t seed_id, int64_t n);
nc_struct_SimState nc_fn_step_physics(nc_struct_SimState st, int64_t n);
int64_t nc_fn_hash_sim_state(nc_vec_i64 restrict px, nc_vec_i64 restrict py, nc_vec_i64 restrict energy, int64_t n);

#endif /* NC_MOD_PHYSICS_H */
