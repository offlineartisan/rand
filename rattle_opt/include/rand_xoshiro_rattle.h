#ifndef RAND_XOSHIRO_RATTLE_H
#define RAND_XOSHIRO_RATTLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Preconditions for all functions below:
 *   - state_ptr != NULL, state_len >= 4
 *   - out_ptr != NULL (when out_len > 0)
 *   - state and out must not alias
 */

void rand_xoshiro256pp_fill_u64_base_ffi(
    uint64_t *state_ptr, size_t state_len,
    uint64_t *out_ptr, size_t out_len);

void rand_xoshiro256pp_fill_u64_opt_ffi(
    uint64_t *state_ptr, size_t state_len,
    uint64_t *out_ptr, size_t out_len);

void rand_xoshiro128pp_fill_u32_base_ffi(
    uint32_t *state_ptr, size_t state_len,
    uint32_t *out_ptr, size_t out_len);

void rand_xoshiro128pp_fill_u32_opt_ffi(
    uint32_t *state_ptr, size_t state_len,
    uint32_t *out_ptr, size_t out_len);

#ifdef __cplusplus
}
#endif

#endif /* RAND_XOSHIRO_RATTLE_H */
