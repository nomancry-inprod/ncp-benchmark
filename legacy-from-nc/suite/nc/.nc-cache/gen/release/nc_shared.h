#ifndef NC_SHARED_H
#define NC_SHARED_H
#define NC_RT_USE_OBJ 1
#define NC_NEEDS_OS_HEADERS 1
#define NC_RT_SLIM 1
#define NC_NO_REUSE_COUNT 1
#define NC_NO_LIVE_COUNT 1
#define NC_RT_NEED_SIGNALS_V21 1
#define NC_RT_NEED_STDLIB_V26 1
#ifndef NC_RT_H
#define NC_RT_H

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE) && !defined(_GNU_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#if !defined(_WIN32) && defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Opt-in link-time guard for allocation-free (#[no_heap]) translation units.
 * Compiling with -DNC_NO_HEAP=1 turns any malloc/calloc/realloc call into a
 * reference to an undefined symbol so heap usage fails cleanly at link time. */
#if defined(NC_NO_HEAP) && (NC_NO_HEAP != 0)
extern void* nc_no_heap_forbidden_alloc(void);
#undef malloc
#undef calloc
#undef realloc
#define malloc(sz) nc_no_heap_forbidden_alloc()
#define calloc(nmemb, sz) nc_no_heap_forbidden_alloc()
#define realloc(ptr, sz) nc_no_heap_forbidden_alloc()
#endif

#ifdef NC_USE_AUDITED_CRYPTO
#include "nc_crypto_audited.h"
#endif

#if defined(NC_RT_BUILD_OBJ)
#define NC_RT_GLOBAL
#define NC_RT_API
#elif defined(NC_RT_USE_OBJ)
#define NC_RT_GLOBAL extern
#define NC_RT_API extern
#else
#define NC_RT_GLOBAL static
#define NC_RT_API static inline
#endif

#if !defined(NC_RT_USE_OBJ) || defined(NC_NEEDS_OS_HEADERS)
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <process.h>
#include <bcrypt.h>
#include <wincrypt.h>
#ifdef _MSC_VER
#include <intrin.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")
#endif
typedef SOCKET nc_sock_t;
typedef int nc_io_len_t;
#define NC_INVALID_SOCK INVALID_SOCKET
#define nc_close_sock(s) closesocket(s)
#ifndef NC_RT_USE_OBJ
NC_RT_API void nc_net_init(void) {
    static bool nc_wsa_inited = false;
    if (!nc_wsa_inited) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0) {
            nc_wsa_inited = true;
        }
    }
}
#else
NC_RT_API void nc_net_init(void);
#endif
#else
#include <pthread.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/random.h>
#endif
typedef int nc_sock_t;
typedef size_t nc_io_len_t;
#define NC_INVALID_SOCK (-1)
#define nc_close_sock(s) close(s)
#ifndef NC_RT_USE_OBJ
NC_RT_API void nc_net_init(void) {}
#else
NC_RT_API void nc_net_init(void);
#endif
#endif
#else
#ifdef _WIN32
typedef uintptr_t nc_sock_t;
typedef int nc_io_len_t;
#define NC_INVALID_SOCK ((nc_sock_t)(~((uintptr_t)0)))
#else
typedef int nc_sock_t;
typedef size_t nc_io_len_t;
#define NC_INVALID_SOCK (-1)
#endif
NC_RT_API void nc_net_init(void);
#endif

/* The runtime is a header of static inline helpers and most translation units
 * use only a fraction of them. Suppress unused-function warnings for this
 * header only (pushed here, popped at the end of the file) so strict
 * -Wall -Wextra -Werror builds stay clean without hiding warnings in the
 * generated program code that follows the header. */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif

typedef const char* nc_str;

/* A spawned task, as `Task[T]`. See nc_async_runtime.h. Declared here so
 * that collections and structs can hold one. */
#ifndef NC_TASK_HANDLE_DEFINED
#define NC_TASK_HANDLE_DEFINED
struct nc_task_state;
typedef struct {
    struct nc_task_state* state;
    uint64_t                  gen;
} nc_task_handle_t;
#endif

/* Overridable parser resource limits (ROADMAP #10) */
#ifndef NC_MAX_PARSE_BYTES
#define NC_MAX_PARSE_BYTES (16u * 1024u * 1024u)
#endif
#ifndef NC_MAX_JSON_DEPTH
#define NC_MAX_JSON_DEPTH 64
#endif
#ifndef NC_MAX_CSV_COLS
#define NC_MAX_CSV_COLS 4096
#endif
#ifndef NC_MAX_TOML_LINES
#define NC_MAX_TOML_LINES 65536
#endif

static inline int nc_check_max_bytes(const char* s, size_t max_bytes, size_t* out_len) {
    size_t i = 0u;
    if (!s) return 0;
    while (i <= max_bytes) {
        if (s[i] == '\0') {
            if (out_len) *out_len = i;
            return 1;
        }
        i++;
    }
    return 0;
}

/* Global Perceus RC telemetry (useful for leak & reuse verification) */
#ifndef NC_RT_USE_OBJ
NC_RT_GLOBAL int64_t nc_rc_live_allocs = 0;
NC_RT_GLOBAL int64_t nc_rc_in_place_reuses = 0;
NC_RT_GLOBAL int nc_str_rc_mt = 0;
#else
NC_RT_GLOBAL int64_t nc_rc_live_allocs;
NC_RT_GLOBAL int64_t nc_rc_in_place_reuses;
NC_RT_GLOBAL int nc_str_rc_mt;
#endif

/* Counts are plain until the first thread is made and atomic after it, so a
   value may be shared between threads: a write copies any buffer whose count is
   above one. The release in the last decrement pairs with the acquire in
   nc_rc_is_unique, so whoever finds itself the only owner sees every read
   the former owners made. Compilers without atomic builtins take a lock. */
#if !defined(NC_RC_NO_ATOMICS) && (defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__))
#define NC_RC_ATOMICS 1
#elif !defined(_WIN32)
static pthread_mutex_t nc_rc_mu = PTHREAD_MUTEX_INITIALIZER;
#else
#error "Nomancry needs atomic reference counts: build with MSVC, GCC or Clang"
#endif

static inline int64_t nc_rc_add(int64_t* count, int64_t delta) {
    if (!nc_str_rc_mt) return *count += delta;
#if !defined(NC_RC_ATOMICS)
    pthread_mutex_lock(&nc_rc_mu);
    int64_t now = *count += delta;
    pthread_mutex_unlock(&nc_rc_mu);
    return now;
#elif defined(_MSC_VER)
    return InterlockedExchangeAdd64((volatile LONG64*)count, delta) + delta;
#else
    return __atomic_add_fetch(count, delta, __ATOMIC_ACQ_REL);
#endif
}

static inline int64_t nc_rc_load(int64_t* count) {
    if (!nc_str_rc_mt) return *count;
#if !defined(NC_RC_ATOMICS)
    pthread_mutex_lock(&nc_rc_mu);
    int64_t now = *count;
    pthread_mutex_unlock(&nc_rc_mu);
    return now;
#elif defined(_MSC_VER)
    return InterlockedCompareExchange64((volatile LONG64*)count, 0, 0);
#else
    return __atomic_load_n(count, __ATOMIC_ACQUIRE);
#endif
}

static inline bool nc_rc_is_unique(int64_t* count) {
    return nc_rc_load(count) == 1;
}

/* Every write bumps the reuse counter and every buffer the live counter, so once
   threads share their cache lines they cost more than the work itself. Generated
   programs define NC_NO_REUSE_COUNT and NC_NO_LIVE_COUNT unless they call
   rc_reuses() and rc_live(). */
#ifdef NC_NO_LIVE_COUNT
#define NC_COUNT_LIVE(n) ((void)0)
#else
#define NC_COUNT_LIVE(n) ((void)nc_rc_add(&nc_rc_live_allocs, (n)))
#endif
#ifdef NC_NO_REUSE_COUNT
#define NC_COUNT_REUSE() ((void)0)
#else
#define NC_COUNT_REUSE() ((void)nc_rc_add(&nc_rc_in_place_reuses, 1))
#endif

/* nc_str_len is defined after the Perceus RC string table below for O(1) cached length. */

static inline void nc_print(nc_str s) {
    printf("%s\n", s ? s : "");
    fflush(stdout);
}

static inline void nc_stdout_write(nc_str s) {
    if (s) {
        size_t len = strlen(s);
        if (len > 0U) {
            (void)fwrite(s, 1U, len, stdout);
        }
    }
    fflush(stdout);
}

static inline void nc_stdout_flush(void) {
    fflush(stdout);
}

static inline void nc_print_i64(int64_t n) {
    printf("%lld\n", (long long)n);
    fflush(stdout);
}

static inline void nc_print_bool(bool b) {
    printf("%s\n", b ? "true" : "false");
    fflush(stdout);
}

static inline void nc_print_f64(double x) {
    printf("%.15g\n", x);
    fflush(stdout);
}

static inline void nc_print_u8(uint8_t n) {
    printf("%u\n", (unsigned)n);
    fflush(stdout);
}

static inline void nc_print_u32(uint32_t n) {
    printf("%lu\n", (unsigned long)n);
    fflush(stdout);
}

static inline void nc_print_u64(uint64_t n) {
    printf("%llu\n", (unsigned long long)n);
    fflush(stdout);
}

static inline double nc_i64_to_f64(int64_t n) {
    return (double)n;
}

static inline int64_t nc_u8_to_i64(uint8_t n) {
    return (int64_t)n;
}

static inline int64_t nc_u32_to_i64(uint32_t n) {
    return (int64_t)n;
}

static inline int64_t nc_u64_to_i64(uint64_t n) {
    if (n <= (uint64_t)INT64_MAX) return (int64_t)n;
    return -1 - (int64_t)(UINT64_MAX - n);
}

static inline uint64_t nc_i64_to_u64(int64_t n) {
    return (uint64_t)n;
}

static inline int64_t nc_f64_to_i64(double x) {
    return (int64_t)x;
}

static inline double nc_f64_abs(double x) {
    return x < 0.0 ? -x : x;
}

static inline void nc_print_f32(float x) {
    printf("%.7g\n", (double)x);
    fflush(stdout);
}

static inline float nc_i64_to_f32(int64_t n) {
    return (float)n;
}

static inline int64_t nc_f32_to_i64(float x) {
    return (int64_t)x;
}

static inline double nc_f32_to_f64(float x) {
    return (double)x;
}

static inline float nc_f64_to_f32(double x) {
    return (float)x;
}

static inline float nc_f32_abs(float x) {
    return x < 0.0f ? -x : x;
}

#if defined(__GNUC__) || defined(__clang__)
#define NC_MOCK_UNUSED __attribute__((unused))
#else
#define NC_MOCK_UNUSED
#endif
typedef void (*nc_mock_fn_t)(void);
#if defined(_MSC_VER)
static __declspec(thread) int64_t (*nc_mock_clock_now_ms_fn)(void*) = NULL;
static __declspec(thread) void* nc_mock_clock_now_ms_env = NULL;
static __declspec(thread) nc_mock_fn_t nc_mock_fs_read_fn = NULL;
static __declspec(thread) void* nc_mock_fs_read_env = NULL;
static __declspec(thread) nc_mock_fn_t nc_mock_env_get_fn = NULL;
static __declspec(thread) void* nc_mock_env_get_env = NULL;
static __declspec(thread) nc_mock_fn_t nc_mock_http_get_fn = NULL;
static __declspec(thread) void* nc_mock_http_get_env = NULL;
static __declspec(thread) nc_mock_fn_t nc_mock_csprng_u64_fn = NULL;
static __declspec(thread) void* nc_mock_csprng_u64_env = NULL;
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
static _Thread_local NC_MOCK_UNUSED int64_t (*nc_mock_clock_now_ms_fn)(void*) = NULL;
static _Thread_local NC_MOCK_UNUSED void* nc_mock_clock_now_ms_env = NULL;
static _Thread_local NC_MOCK_UNUSED nc_mock_fn_t nc_mock_fs_read_fn = NULL;
static _Thread_local NC_MOCK_UNUSED void* nc_mock_fs_read_env = NULL;
static _Thread_local NC_MOCK_UNUSED nc_mock_fn_t nc_mock_env_get_fn = NULL;
static _Thread_local NC_MOCK_UNUSED void* nc_mock_env_get_env = NULL;
static _Thread_local NC_MOCK_UNUSED nc_mock_fn_t nc_mock_http_get_fn = NULL;
static _Thread_local NC_MOCK_UNUSED void* nc_mock_http_get_env = NULL;
static _Thread_local NC_MOCK_UNUSED nc_mock_fn_t nc_mock_csprng_u64_fn = NULL;
static _Thread_local NC_MOCK_UNUSED void* nc_mock_csprng_u64_env = NULL;
#else
static __thread NC_MOCK_UNUSED int64_t (*nc_mock_clock_now_ms_fn)(void*) = NULL;
static __thread NC_MOCK_UNUSED void* nc_mock_clock_now_ms_env = NULL;
static __thread NC_MOCK_UNUSED nc_mock_fn_t nc_mock_fs_read_fn = NULL;
static __thread NC_MOCK_UNUSED void* nc_mock_fs_read_env = NULL;
static __thread NC_MOCK_UNUSED nc_mock_fn_t nc_mock_env_get_fn = NULL;
static __thread NC_MOCK_UNUSED void* nc_mock_env_get_env = NULL;
static __thread NC_MOCK_UNUSED nc_mock_fn_t nc_mock_http_get_fn = NULL;
static __thread NC_MOCK_UNUSED void* nc_mock_http_get_env = NULL;
static __thread NC_MOCK_UNUSED nc_mock_fn_t nc_mock_csprng_u64_fn = NULL;
static __thread NC_MOCK_UNUSED void* nc_mock_csprng_u64_env = NULL;
#endif

/* Checked i64 arithmetic: overflow or division by zero traps with exit code 106. */
/* === Call-stack trace for runtime traps ===
   Compiled out under NC_HARDENED (zero-oracle), and in release builds unless
   they ask for it, because the bookkeeping dominates small recursive functions. */
#if defined(NC_HARDENED) || (defined(NDEBUG) && !defined(NC_STACK_TRACE))
#define NC_NO_FRAMES 1
#endif
#if defined(NC_NO_FRAMES)
static inline void nc_frame_push(const char* fn_name, const char* file, int line) {
    (void)fn_name; (void)file; (void)line;
}
static inline void nc_frame_pop(void) {}
static inline void nc_print_stacktrace(void) {}
#else
#define NC_MAX_FRAMES 64
typedef struct {
    const char* fn;
    const char* file;
    int line;
} nc_frame_t;
#if defined(_MSC_VER)
static __declspec(thread) nc_frame_t nc_frames[NC_MAX_FRAMES];
static __declspec(thread) int nc_frame_top = 0;
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
static _Thread_local nc_frame_t nc_frames[NC_MAX_FRAMES];
static _Thread_local int nc_frame_top = 0;
#else
static __thread nc_frame_t nc_frames[NC_MAX_FRAMES];
static __thread int nc_frame_top = 0;
#endif
static inline void nc_frame_push(const char* fn_name, const char* file, int line) {
    if (nc_frame_top < NC_MAX_FRAMES) {
        nc_frames[nc_frame_top].fn = fn_name;
        nc_frames[nc_frame_top].file = file;
        nc_frames[nc_frame_top].line = line;
    }
    nc_frame_top++;
}
static inline void nc_frame_pop(void) {
    if (nc_frame_top > 0) nc_frame_top--;
}

static inline void nc_print_stacktrace(void) {
    int n = nc_frame_top < NC_MAX_FRAMES ? nc_frame_top : NC_MAX_FRAMES;
    if (n <= 0) return;
    fprintf(stderr, "Stack trace:\n");
    for (int i = n - 1; i >= 0; i--) {
        fprintf(stderr, "  at %s (%s:%d)\n", nc_frames[i].fn, nc_frames[i].file, nc_frames[i].line);
    }
}
#endif

#if defined(__GNUC__) || defined(__clang__)
#define NC_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define NC_COLD_NORETURN __attribute__((noreturn, cold, noinline, unused))
#define NC_COLD __attribute__((cold, noinline, unused))
#else
#define NC_UNLIKELY(x) (x)
#define NC_COLD_NORETURN
#define NC_COLD
#endif

static NC_COLD_NORETURN void nc_arith_fail(const char* op) {
    fprintf(stderr, "NC ARITHMETIC FAILURE: i64 overflow or division by zero in '%s'\n", op);
    nc_print_stacktrace();
    exit(106);
}

static inline int64_t nc_i64_add(int64_t a, int64_t b) {
#if defined(__GNUC__) || defined(__clang__)
    int64_t r;
    if (NC_UNLIKELY(__builtin_add_overflow(a, b, &r))) nc_arith_fail("+");
    return r;
#else
    if (NC_UNLIKELY((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b))) nc_arith_fail("+");
    return a + b;
#endif
}

static inline int64_t nc_i64_sub(int64_t a, int64_t b) {
#if defined(__GNUC__) || defined(__clang__)
    int64_t r;
    if (NC_UNLIKELY(__builtin_sub_overflow(a, b, &r))) nc_arith_fail("-");
    return r;
#else
    if (NC_UNLIKELY((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b))) nc_arith_fail("-");
    return a - b;
#endif
}

static inline int64_t nc_i64_mul(int64_t a, int64_t b) {
#if defined(__GNUC__) || defined(__clang__)
    int64_t r;
    if (NC_UNLIKELY(__builtin_mul_overflow(a, b, &r))) nc_arith_fail("*");
    return r;
#else
    if (a != 0) {
        if (a > 0) {
            if (b > 0) {
                if (NC_UNLIKELY(a > INT64_MAX / b)) nc_arith_fail("*");
            } else {
                if (NC_UNLIKELY(b < INT64_MIN / a)) nc_arith_fail("*");
            }
        } else {
            if (b > 0) {
                if (NC_UNLIKELY(a < INT64_MIN / b)) nc_arith_fail("*");
            } else {
                if (NC_UNLIKELY(b < INT64_MAX / a)) nc_arith_fail("*");
            }
        }
    }
    return a * b;
#endif
}

static inline int64_t nc_i64_div(int64_t a, int64_t b) {
    if (NC_UNLIKELY(b == 0)) nc_arith_fail("/");
    if (NC_UNLIKELY(a == INT64_MIN && b == -1)) nc_arith_fail("/");
    return a / b;
}

static inline int64_t nc_i64_mod(int64_t a, int64_t b) {
    if (NC_UNLIKELY(b == 0)) nc_arith_fail("%");
    if (NC_UNLIKELY(a == INT64_MIN && b == -1)) nc_arith_fail("%");
    return a % b;
}

static inline int64_t nc_i64_neg(int64_t a) {
    if (NC_UNLIKELY(a == INT64_MIN)) nc_arith_fail("-");
    return -a;
}

/* Explicit two's-complement wrapping arithmetic (never traps). */
static inline int64_t nc_i64_wrapping_add(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a + (uint64_t)b);
}

static inline int64_t nc_i64_wrapping_sub(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a - (uint64_t)b);
}

static inline int64_t nc_i64_wrapping_mul(int64_t a, int64_t b) {
    return (int64_t)((uint64_t)a * (uint64_t)b);
}

static inline int64_t nc_i64_wrapping_neg(int64_t a) {
    return (int64_t)(0ULL - (uint64_t)a);
}

/* Portable branchless i64 select: returns `a` if `cond` is true, else `b`. */
static inline int64_t nc_i64_select(bool cond, int64_t a, int64_t b) {
    uint64_t mask = (uint64_t)0 - (uint64_t)(cond != 0);
    return (int64_t)(((uint64_t)a & mask) | ((uint64_t)b & ~mask));
}

static NC_COLD_NORETURN void nc_arith_fail_ty(const char* ty, const char* op) {
    fprintf(stderr, "NC ARITHMETIC FAILURE: %s overflow or division by zero in '%s'\n", ty, op);
    exit(106);
}

static NC_COLD_NORETURN void nc_shift_fail(int64_t n, int width) {
    fprintf(stderr, "NC BOUNDS FAILURE: shift/rotate amount %lld out of range 0..%d\n",
            (long long)n, width - 1);
    exit(102);
}

/* Checked unsigned arithmetic (traps with exit code 106). */
static inline uint8_t nc_u8_add(uint8_t a, uint8_t b) {
    unsigned r = (unsigned)a + (unsigned)b;
    if (r > 255U) nc_arith_fail_ty("u8", "+");
    return (uint8_t)r;
}

static inline uint8_t nc_u8_sub(uint8_t a, uint8_t b) {
    if ((unsigned)a < (unsigned)b) nc_arith_fail_ty("u8", "-");
    return (uint8_t)((unsigned)a - (unsigned)b);
}

static inline uint8_t nc_u8_mul(uint8_t a, uint8_t b) {
    unsigned r = (unsigned)a * (unsigned)b;
    if (r > 255U) nc_arith_fail_ty("u8", "*");
    return (uint8_t)r;
}

static inline uint8_t nc_u8_div(uint8_t a, uint8_t b) {
    if (b == 0) nc_arith_fail_ty("u8", "/");
    return (uint8_t)(a / b);
}

static inline uint8_t nc_u8_mod(uint8_t a, uint8_t b) {
    if (b == 0) nc_arith_fail_ty("u8", "%");
    return (uint8_t)(a % b);
}

static inline uint32_t nc_u32_add(uint32_t a, uint32_t b) {
    uint64_t r = (uint64_t)a + (uint64_t)b;
    if (r > UINT32_MAX) nc_arith_fail_ty("u32", "+");
    return (uint32_t)r;
}

static inline uint32_t nc_u32_sub(uint32_t a, uint32_t b) {
    if (a < b) nc_arith_fail_ty("u32", "-");
    return a - b;
}

static inline uint32_t nc_u32_mul(uint32_t a, uint32_t b) {
    uint64_t r = (uint64_t)a * (uint64_t)b;
    if (r > UINT32_MAX) nc_arith_fail_ty("u32", "*");
    return (uint32_t)r;
}

static inline uint32_t nc_u32_div(uint32_t a, uint32_t b) {
    if (b == 0) nc_arith_fail_ty("u32", "/");
    return a / b;
}

static inline uint32_t nc_u32_mod(uint32_t a, uint32_t b) {
    if (b == 0) nc_arith_fail_ty("u32", "%");
    return a % b;
}

static inline uint64_t nc_u64_add(uint64_t a, uint64_t b) {
    if (a > UINT64_MAX - b) nc_arith_fail_ty("u64", "+");
    return a + b;
}

static inline uint64_t nc_u64_sub(uint64_t a, uint64_t b) {
    if (a < b) nc_arith_fail_ty("u64", "-");
    return a - b;
}

static inline uint64_t nc_u64_mul(uint64_t a, uint64_t b) {
    if (a != 0 && b > UINT64_MAX / a) nc_arith_fail_ty("u64", "*");
    return a * b;
}

static inline uint64_t nc_u64_div(uint64_t a, uint64_t b) {
    if (b == 0) nc_arith_fail_ty("u64", "/");
    return a / b;
}

static inline uint64_t nc_u64_mod(uint64_t a, uint64_t b) {
    if (b == 0) nc_arith_fail_ty("u64", "%");
    return a % b;
}

/* Checked shifts and rotations (out-of-range amount traps with exit code 102). */
static inline int64_t nc_i64_shl(int64_t a, int64_t n) {
    if (n < 0 || n >= 64) nc_shift_fail(n, 64);
    return nc_u64_to_i64((uint64_t)a << (unsigned)n);
}

static inline int64_t nc_i64_shr(int64_t a, int64_t n) {
    if (n < 0 || n >= 64) nc_shift_fail(n, 64);
    if (a < 0) return nc_u64_to_i64(~((~(uint64_t)a) >> (unsigned)n));
    return (int64_t)((uint64_t)a >> (unsigned)n);
}

static inline uint8_t nc_u8_shl(uint8_t a, int64_t n) {
    if (n < 0 || n >= 8) nc_shift_fail(n, 8);
    return (uint8_t)((unsigned)a << (unsigned)n);
}

static inline uint8_t nc_u8_shr(uint8_t a, int64_t n) {
    if (n < 0 || n >= 8) nc_shift_fail(n, 8);
    return (uint8_t)((unsigned)a >> (unsigned)n);
}

static inline uint32_t nc_u32_shl(uint32_t a, int64_t n) {
    if (n < 0 || n >= 32) nc_shift_fail(n, 32);
    return (uint32_t)((uint64_t)a << (unsigned)n);
}

static inline uint32_t nc_u32_shr(uint32_t a, int64_t n) {
    if (n < 0 || n >= 32) nc_shift_fail(n, 32);
    return a >> (unsigned)n;
}

static inline uint64_t nc_u64_shl(uint64_t a, int64_t n) {
    if (n < 0 || n >= 64) nc_shift_fail(n, 64);
    return a << (unsigned)n;
}

static inline uint64_t nc_u64_shr(uint64_t a, int64_t n) {
    if (n < 0 || n >= 64) nc_shift_fail(n, 64);
    return a >> (unsigned)n;
}

static inline int64_t nc_i64_rotl(int64_t a, int64_t n) {
    if (n < 0 || n >= 64) nc_shift_fail(n, 64);
    unsigned s = (unsigned)n;
    uint64_t v = (uint64_t)a;
    if (s == 0) return a;
    return nc_u64_to_i64((v << s) | (v >> (64U - s)));
}

static inline int64_t nc_i64_rotr(int64_t a, int64_t n) {
    if (n < 0 || n >= 64) nc_shift_fail(n, 64);
    unsigned s = (unsigned)n;
    uint64_t v = (uint64_t)a;
    if (s == 0) return a;
    return nc_u64_to_i64((v >> s) | (v << (64U - s)));
}

static inline uint8_t nc_u8_rotl(uint8_t a, int64_t n) {
    if (n < 0 || n >= 8) nc_shift_fail(n, 8);
    unsigned s = (unsigned)n;
    unsigned v = (unsigned)a;
    if (s == 0) return a;
    return (uint8_t)(((v << s) | (v >> (8U - s))) & 0xFFU);
}

static inline uint8_t nc_u8_rotr(uint8_t a, int64_t n) {
    if (n < 0 || n >= 8) nc_shift_fail(n, 8);
    unsigned s = (unsigned)n;
    unsigned v = (unsigned)a;
    if (s == 0) return a;
    return (uint8_t)(((v >> s) | (v << (8U - s))) & 0xFFU);
}

static inline uint32_t nc_u32_rotl(uint32_t a, int64_t n) {
    if (n < 0 || n >= 32) nc_shift_fail(n, 32);
    unsigned s = (unsigned)n;
    if (s == 0) return a;
    return (uint32_t)((a << s) | (a >> (32U - s)));
}

static inline uint32_t nc_u32_rotr(uint32_t a, int64_t n) {
    if (n < 0 || n >= 32) nc_shift_fail(n, 32);
    unsigned s = (unsigned)n;
    if (s == 0) return a;
    return (uint32_t)((a >> s) | (a << (32U - s)));
}

static inline uint64_t nc_u64_rotl(uint64_t a, int64_t n) {
    if (n < 0 || n >= 64) nc_shift_fail(n, 64);
    unsigned s = (unsigned)n;
    if (s == 0) return a;
    return (a << s) | (a >> (64U - s));
}

static inline uint64_t nc_u64_rotr(uint64_t a, int64_t n) {
    if (n < 0 || n >= 64) nc_shift_fail(n, 64);
    unsigned s = (unsigned)n;
    if (s == 0) return a;
    return (a >> s) | (a << (64U - s));
}

static inline int64_t nc_rc_live(void) {
    return nc_rc_load(&nc_rc_live_allocs);
}

static inline int64_t nc_rc_reuses(void) {
    return nc_rc_load(&nc_rc_in_place_reuses);
}

/* === Perceus RC Dynamic String Table (safe for C string literals & argv) === */
typedef struct {
    uintptr_t ptr;
    uint64_t rc;
    size_t len;
    size_t cap;
    uint8_t state; /* 0 = empty, 1 = occupied, 2 = tombstone */
    bool secret;   /* clear the bytes before freeing, whichever reference drops last */
} nc_str_rc_entry;

/*
 * The table is split into shards, each with its own lock, so that threads working
 * on different strings do not wait for each other. A string's address picks its shard.
 */
#define NC_STR_RC_SHARDS 64U /* 2^6: see nc_str_rc_shard_of */
typedef struct {
    nc_str_rc_entry* tab;
    size_t cap;
    size_t used;
    int64_t live;
    uint64_t len_gen; /* goes up when a cached length may be stale; used once threads exist */
#ifdef _WIN32
    volatile LONG lock;
#else
    pthread_mutex_t lock;
#endif
    char pad[64]; /* keeps two shards out of one cache line */
} nc_str_rc_shard;

#ifndef NC_RT_USE_OBJ
#ifdef _WIN32
#define NC_STR_RC_S1 { NULL, 0U, 0U, 0, 0U, 0, { 0 } }
#else
#define NC_STR_RC_S1 { NULL, 0U, 0U, 0, 0U, PTHREAD_MUTEX_INITIALIZER, { 0 } }
#endif
#define NC_STR_RC_S4 NC_STR_RC_S1, NC_STR_RC_S1, NC_STR_RC_S1, NC_STR_RC_S1
#define NC_STR_RC_S16 NC_STR_RC_S4, NC_STR_RC_S4, NC_STR_RC_S4, NC_STR_RC_S4
NC_RT_GLOBAL nc_str_rc_shard nc_str_rc_shards[NC_STR_RC_SHARDS] = {
    NC_STR_RC_S16, NC_STR_RC_S16, NC_STR_RC_S16, NC_STR_RC_S16
};
/* The generation of every shard while one thread runs, and of arena resets. */
NC_RT_GLOBAL uint64_t nc_str_rc_len_gen = 1U;

NC_RT_API void nc_str_rc_lock(nc_str_rc_shard* sh) {
    if (!nc_str_rc_mt) return;
#ifdef _WIN32
    while (InterlockedCompareExchange(&sh->lock, 1, 0) != 0) {
        Sleep(0);
    }
#else
    pthread_mutex_lock(&sh->lock);
#endif
}
NC_RT_API void nc_str_rc_unlock(nc_str_rc_shard* sh) {
    if (!nc_str_rc_mt) return;
#ifdef _WIN32
    InterlockedExchange(&sh->lock, 0);
#else
    pthread_mutex_unlock(&sh->lock);
#endif
}
#else
NC_RT_GLOBAL nc_str_rc_shard nc_str_rc_shards[NC_STR_RC_SHARDS];
NC_RT_GLOBAL uint64_t nc_str_rc_len_gen;
NC_RT_API void nc_str_rc_lock(nc_str_rc_shard* sh);
NC_RT_API void nc_str_rc_unlock(nc_str_rc_shard* sh);
#endif

/*
 * True when `p` points into the program file, as every string literal does. Such a
 * string is never in the table, so the lock can be skipped: a literal used by all
 * threads would otherwise make them queue. A false answer is always safe.
 */
#if defined(__ELF__) && !defined(__wasm__) && (defined(__GNUC__) || defined(__clang__)) && !defined(__TINYC__)
extern char __executable_start[] __attribute__((weak));
extern char _end[] __attribute__((weak));
static inline bool nc_str_is_static(const void* p) {
    uintptr_t lo = (uintptr_t)__executable_start;
    return lo != 0U && (uintptr_t)p >= lo && (uintptr_t)p < (uintptr_t)_end;
}
#elif defined(__APPLE__)
/* Names that the linker defines. */
extern const char nc_cstring_start[] __asm("section$start$__TEXT$__cstring");
extern const char nc_cstring_end[] __asm("section$end$__TEXT$__cstring");
static inline bool nc_str_is_static(const void* p) {
    return (uintptr_t)p >= (uintptr_t)nc_cstring_start && (uintptr_t)p < (uintptr_t)nc_cstring_end;
}
#elif defined(_WIN32)
extern IMAGE_DOS_HEADER __ImageBase;
static inline bool nc_str_is_static(const void* p) {
    const char* base = (const char*)&__ImageBase;
    const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)(const void*)(base + __ImageBase.e_lfanew);
    return (uintptr_t)p - (uintptr_t)base < (uintptr_t)nt->OptionalHeader.SizeOfImage;
}
#else
static inline bool nc_str_is_static(const void* p) {
    (void)p;
    return false;
}
#endif

static inline nc_str_rc_shard* nc_str_rc_shard_of(uintptr_t p) {
    /* Every address bit counts: threads get equal offsets in different malloc arenas. */
    return &nc_str_rc_shards[((uint64_t)(p >> 4) * 0x9E3779B97F4A7C15ULL) >> 58];
}

static inline size_t nc_str_rc_hash(uintptr_t p) {
    uint64_t x = (uint64_t)p;
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return (size_t)x;
}

static inline void nc_str_cc_flush_shard(nc_str_rc_shard* sh);
static inline void nc_str_rc_grow(nc_str_rc_shard* sh) {
    if (!nc_str_rc_mt) nc_str_cc_flush_shard(sh);
    size_t live = (sh->live > 0) ? (size_t)sh->live : 0U;
    size_t new_cap = sh->cap == 0U
        ? 16U
        : ((live * 2U >= sh->cap) ? (sh->cap * 2U) : sh->cap);
    nc_str_rc_entry* nt = (nc_str_rc_entry*)calloc(new_cap, sizeof(nc_str_rc_entry));
    if (!nt) exit(103);
    size_t mask = new_cap - 1U;
    size_t used = 0U;
    for (size_t i = 0U; i < sh->cap; i++) {
        if (sh->tab[i].state == 1U) {
            size_t idx = nc_str_rc_hash(sh->tab[i].ptr) & mask;
            while (nt[idx].state == 1U) idx = (idx + 1U) & mask;
            nt[idx] = sh->tab[i];
            used++;
        }
    }
    free(sh->tab);
    sh->tab = nt;
    sh->cap = new_cap;
    sh->used = used;
}

/* Linear-probing backward-shift deletion (must hold nc_str_rc_lock). */
static inline void nc_str_rc_erase_at(nc_str_rc_shard* sh, size_t idx, size_t mask) {
    size_t hole = idx;
    size_t cur = (idx + 1U) & mask;
    while (sh->tab[cur].state == 1U) {
        size_t home = nc_str_rc_hash(sh->tab[cur].ptr) & mask;
        if ((hole <= cur) ? (home <= hole || home > cur) : (home <= hole && home > cur)) {
            sh->tab[hole] = sh->tab[cur];
            hole = cur;
        }
        cur = (cur + 1U) & mask;
    }
    sh->tab[hole].ptr = 0U;
    sh->tab[hole].rc = 0U;
    sh->tab[hole].len = 0U;
    sh->tab[hole].cap = 0U;
    sh->tab[hole].secret = false;
    sh->tab[hole].state = 0U;
    if (sh->used > 0U) sh->used--;
}

static inline int64_t nc_str_rc_live_fast(nc_str_rc_shard* sh) {
    if (!nc_str_rc_mt) return sh->live;
#if defined(__GNUC__) || defined(__clang__)
    return __atomic_load_n(&sh->live, __ATOMIC_ACQUIRE);
#elif defined(_MSC_VER)
    return InterlockedCompareExchange64((volatile LONG64*)&sh->live, 0, 0);
#else
    return sh->live;
#endif
}

/* Must be called while holding the shard's lock. */
static inline void nc_str_rc_live_add(nc_str_rc_shard* sh, int64_t delta) {
    if (!nc_str_rc_mt) { sh->live += delta; return; }
#if defined(__GNUC__) || defined(__clang__)
    __atomic_store_n(&sh->live, sh->live + delta, __ATOMIC_RELEASE);
#elif defined(_MSC_VER)
    InterlockedExchangeAdd64((volatile LONG64*)&sh->live, delta);
#else
    sh->live += delta;
#endif
}

/* Both parts only go up, so their sum changes whenever one does. */
static inline uint64_t nc_str_rc_len_gen_fast(nc_str_rc_shard* sh) {
    if (!nc_str_rc_mt) return nc_str_rc_len_gen + sh->len_gen;
#if defined(__GNUC__) || defined(__clang__)
    return __atomic_load_n(&nc_str_rc_len_gen, __ATOMIC_ACQUIRE) + __atomic_load_n(&sh->len_gen, __ATOMIC_ACQUIRE);
#elif defined(_MSC_VER)
    return (uint64_t)InterlockedCompareExchange64((volatile LONG64*)&nc_str_rc_len_gen, 0, 0)
        + (uint64_t)InterlockedCompareExchange64((volatile LONG64*)&sh->len_gen, 0, 0);
#else
    return nc_str_rc_len_gen + sh->len_gen;
#endif
}

/* Must be called while holding the shard's lock. */
static inline void nc_str_rc_bump_len_gen(nc_str_rc_shard* sh) {
    if (!nc_str_rc_mt) { nc_str_rc_len_gen++; return; }
#if defined(__GNUC__) || defined(__clang__)
    __atomic_store_n(&sh->len_gen, sh->len_gen + 1U, __ATOMIC_RELEASE);
#elif defined(_MSC_VER)
    InterlockedIncrement64((volatile LONG64*)&sh->len_gen);
#else
    sh->len_gen++;
#endif
}

/* Single-threaded 1-slot cache for in-place nc_str_concat_take appends.
 * Avoids shard lookup, open-addressing probe, and len_gen bump on repeated appends.
 * Always flushed before any mutation/alias/drop/len read or transition to MT mode. */
static uintptr_t nc_str_cc_ptr = 0U;
static size_t nc_str_cc_len = 0U;
static size_t nc_str_cc_cap = 0U;
static nc_str_rc_shard* nc_str_cc_sh = NULL;
static size_t nc_str_cc_idx = 0U;

static inline void nc_str_cc_flush(void) {
    if (nc_str_cc_ptr != 0U) {
        nc_str_rc_shard* sh = nc_str_cc_sh;
        size_t idx = nc_str_cc_idx;
        if (sh && idx < sh->cap && sh->tab[idx].state == 1U && sh->tab[idx].ptr == nc_str_cc_ptr) {
            sh->tab[idx].len = nc_str_cc_len;
            nc_str_rc_bump_len_gen(sh);
        }
        nc_str_cc_ptr = 0U;
        nc_str_cc_len = 0U;
        nc_str_cc_cap = 0U;
        nc_str_cc_sh = NULL;
        nc_str_cc_idx = 0U;
    }
}

static inline void nc_str_cc_flush_if(uintptr_t ptr) {
    if (!nc_str_rc_mt && nc_str_cc_ptr == ptr) {
        nc_str_cc_flush();
    }
}

static inline void nc_str_cc_flush_shard(nc_str_rc_shard* sh) {
    if (nc_str_cc_sh == sh) {
        nc_str_cc_flush();
    }
}

static inline char* nc_str_own(char* ptr) {
    if (!ptr) return NULL;
    nc_str_rc_shard* sh = nc_str_rc_shard_of((uintptr_t)ptr);
    nc_str_rc_lock(sh);
    if (sh->cap == 0U || (sh->used + 1U) * 10U >= sh->cap * 7U) {
        nc_str_rc_grow(sh);
    }
    size_t mask = sh->cap - 1U;
    uintptr_t key = (uintptr_t)ptr;
    size_t idx = nc_str_rc_hash(key) & mask;
    size_t first_tomb = sh->cap;
    while (sh->tab[idx].state != 0U) {
        if (sh->tab[idx].state == 1U && sh->tab[idx].ptr == key) {
            sh->tab[idx].rc++;
            nc_str_rc_unlock(sh);
            return ptr;
        }
        if (sh->tab[idx].state == 2U && first_tomb == sh->cap) {
            first_tomb = idx;
        }
        idx = (idx + 1U) & mask;
    }
    size_t ins = (first_tomb != sh->cap) ? first_tomb : idx;
    if (sh->tab[ins].state == 0U) sh->used++;
    sh->tab[ins].ptr = key;
    sh->tab[ins].rc = 1U;
    sh->tab[ins].len = 0U;
    sh->tab[ins].cap = 0U;
    sh->tab[ins].secret = false;
    sh->tab[ins].state = 1U;
    nc_str_rc_live_add(sh, 1);
    if (nc_str_rc_mt) nc_str_rc_bump_len_gen(sh);
    nc_str_rc_unlock(sh);
    return ptr;
}

static inline nc_str nc_str_inc(nc_str s) {
    if (!s || nc_str_is_static(s)) return s;
    nc_str_cc_flush_if((uintptr_t)s);
    nc_str_rc_shard* sh = nc_str_rc_shard_of((uintptr_t)s);
    if (nc_str_rc_live_fast(sh) == 0) return s;
    nc_str_rc_lock(sh);
    if (sh->cap > 0U) {
        size_t mask = sh->cap - 1U;
        uintptr_t key = (uintptr_t)s;
        size_t idx = nc_str_rc_hash(key) & mask;
        while (sh->tab[idx].state != 0U) {
            if (sh->tab[idx].state == 1U && sh->tab[idx].ptr == key) {
                sh->tab[idx].rc++;
                break;
            }
            idx = (idx + 1U) & mask;
        }
    }
    nc_str_rc_unlock(sh);
    return s;
}

static inline void nc_zeroize(void* ptr, size_t len);

static inline void nc_str_release(nc_str s, bool wipe) {
    if (!s || nc_str_is_static(s)) return;
    nc_str_cc_flush_if((uintptr_t)s);
    nc_str_rc_shard* sh = nc_str_rc_shard_of((uintptr_t)s);
    if (nc_str_rc_live_fast(sh) == 0) return;
    uintptr_t to_free = 0U;
    nc_str_rc_lock(sh);
    if (sh->cap > 0U) {
        size_t mask = sh->cap - 1U;
        uintptr_t key = (uintptr_t)s;
        size_t idx = nc_str_rc_hash(key) & mask;
        while (sh->tab[idx].state != 0U) {
            if (sh->tab[idx].state == 1U && sh->tab[idx].ptr == key) {
                if (wipe) sh->tab[idx].secret = true;
                if (sh->tab[idx].rc <= 1U) {
                    wipe = sh->tab[idx].secret;
                    to_free = sh->tab[idx].ptr;
                    nc_str_rc_erase_at(sh, idx, mask);
                    nc_str_rc_bump_len_gen(sh);
                    nc_str_rc_live_add(sh, -1);
                } else {
                    sh->tab[idx].rc--;
                }
                break;
            }
            idx = (idx + 1U) & mask;
        }
    }
    nc_str_rc_unlock(sh);
    if (to_free != 0U) {
        if (wipe) nc_zeroize((void*)to_free, strlen((const char*)to_free));
        free((void*)to_free);
    }
}

static inline void nc_str_dec(nc_str s) {
    nc_str_release(s, false);
}

/* Drops a secret[str]. If plain references remain, the last one clears the bytes. */
static inline void nc_str_dec_wipe(nc_str s) {
    nc_str_release(s, true);
}

static inline int64_t nc_str_rc_live(void) {
    int64_t v = 0;
    size_t i;
    for (i = 0; i < NC_STR_RC_SHARDS; i++) {
        nc_str_rc_lock(&nc_str_rc_shards[i]);
        v += nc_str_rc_shards[i].live;
        nc_str_rc_unlock(&nc_str_rc_shards[i]);
    }
    return v;
}

#if (defined(__GNUC__) || defined(__clang__)) && !defined(_WIN32)
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define NC_STR_LEN_TLS _Thread_local
#else
#define NC_STR_LEN_TLS __thread
#endif
/* The last lengths this thread measured. An entry holds while its shard's generation stands. */
typedef struct {
    uintptr_t ptr[4];
    int64_t len[4];
    uint64_t gen[4];
    uint32_t next;
} nc_str_len_tls_cache;
static NC_STR_LEN_TLS nc_str_len_tls_cache nc_str_len_tls;
#define NC_STR_LEN_LIKELY(x) __builtin_expect(!!(x), 1)
#define NC_STR_LEN_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define NC_STR_LEN_NOINLINE __attribute__((noinline, unused))
#else
#define NC_STR_LEN_LIKELY(x) (x)
#define NC_STR_LEN_UNLIKELY(x) (x)
#define NC_STR_LEN_NOINLINE
#endif

/* `gen` was read before the length, so a string freed meanwhile leaves a stale entry, not a wrong one. */
static NC_STR_LEN_NOINLINE int64_t nc_str_len_slow(nc_str s, nc_str_rc_shard* sh, uint64_t gen) {
    uintptr_t key = (uintptr_t)s;
    int64_t res = -1;
    if (!nc_str_is_static(s) && nc_str_rc_live_fast(sh) > 0) {
        nc_str_rc_lock(sh);
        if (sh->cap > 0U) {
            size_t mask = sh->cap - 1U;
            size_t idx = nc_str_rc_hash(key) & mask;
            while (sh->tab[idx].state != 0U) {
                if (sh->tab[idx].state == 1U && sh->tab[idx].ptr == key) {
                    if (sh->tab[idx].cap > 0U) res = (int64_t)sh->tab[idx].len;
                    break;
                }
                idx = (idx + 1U) & mask;
            }
        }
        nc_str_rc_unlock(sh);
    }
    bool from_rc = (res >= 0);
    if (!from_rc) res = (int64_t)strlen(s);
#if defined(NC_STR_LEN_TLS)
    /* Only cache RC-managed strings; foreign C pointers (e.g. SQLite column buffers)
     * may be overwritten in place without bumping any shard generation. */
    if (from_rc) {
        size_t slot = (size_t)(nc_str_len_tls.next++ & 3U);
        nc_str_len_tls.ptr[slot] = key;
        nc_str_len_tls.len[slot] = res;
        nc_str_len_tls.gen[slot] = gen;
    }
#endif
    (void)gen;
    return res;
}

static inline int64_t nc_str_len(nc_str s) {
    if (NC_STR_LEN_UNLIKELY(!s)) return 0;
    uintptr_t key = (uintptr_t)s;
    if (!nc_str_rc_mt && key == nc_str_cc_ptr) return (int64_t)nc_str_cc_len;
    nc_str_rc_shard* sh = nc_str_rc_shard_of(key);
    uint64_t gen = nc_str_rc_len_gen_fast(sh);
#if defined(NC_STR_LEN_TLS)
    if (nc_str_len_tls.ptr[0] == key && nc_str_len_tls.gen[0] == gen) return nc_str_len_tls.len[0];
    if (nc_str_len_tls.ptr[1] == key && nc_str_len_tls.gen[1] == gen) return nc_str_len_tls.len[1];
    if (nc_str_len_tls.ptr[2] == key && nc_str_len_tls.gen[2] == gen) return nc_str_len_tls.len[2];
    if (nc_str_len_tls.ptr[3] == key && nc_str_len_tls.gen[3] == gen) return nc_str_len_tls.len[3];
#endif
    return nc_str_len_slow(s, sh, gen);
}

/* === Deterministic Capability-Boundary Record & Replay Engine (v2.5) === */
static FILE* nc_trace_rec_fp = NULL;
static FILE* nc_trace_rep_fp = NULL;
static bool nc_trace_rec_init = false;
static bool nc_trace_rep_init = false;

static inline void nc_trace_record_line(const char* kind, const char* val) {
    if (!nc_trace_rec_init) {
        nc_trace_rec_init = true;
        const char* path = getenv("NC_TRACE_RECORD");
        if (path && path[0] != '\0') {
            nc_trace_rec_fp = fopen(path, "ab");
        }
    }
    if (!nc_trace_rec_fp) return;
    fprintf(nc_trace_rec_fp, "%s|", kind);
    for (const char* p = val ? val : ""; *p; p++) {
        if (*p == '\\') fputs("\\\\", nc_trace_rec_fp);
        else if (*p == '\n') fputs("\\n", nc_trace_rec_fp);
        else if (*p == '\r') fputs("\\r", nc_trace_rec_fp);
        else fputc(*p, nc_trace_rec_fp);
    }
    fputc('\n', nc_trace_rec_fp);
    fflush(nc_trace_rec_fp);
}

static inline char* nc_trace_replay_next(const char* expected_kind) {
    if (!nc_trace_rep_init) {
        nc_trace_rep_init = true;
        const char* path = getenv("NC_TRACE_REPLAY");
        if (path && path[0] != '\0') {
            nc_trace_rep_fp = fopen(path, "rb");
        }
    }
    if (!nc_trace_rep_fp) return NULL;
    size_t cap = 256U;
    size_t len = 0U;
    char* line = (char*)malloc(cap);
    if (!line) exit(103);
    int ch;
    while ((ch = fgetc(nc_trace_rep_fp)) != EOF) {
        if (ch == '\n') break;
        if (ch == '\r') continue;
        if (len + 1U >= cap) {
            cap *= 2U;
            char* nl = (char*)realloc(line, cap);
            if (!nl) { free(line); exit(103); }
            line = nl;
        }
        line[len++] = (char)ch;
    }
    if (len == 0U && ch == EOF) {
        free(line);
        return NULL;
    }
    line[len] = '\0';
    size_t klen = strlen(expected_kind);
    if (strncmp(line, expected_kind, klen) != 0 || line[klen] != '|') {
        fprintf(stderr, "NC REPLAY MISMATCH: expected '%s|...' got '%s'\n", expected_kind, line);
        free(line);
        exit(107);
    }
    const char* src = line + klen + 1U;
    char* out = (char*)malloc(strlen(src) + 1U);
    if (!out) { free(line); exit(103); }
    size_t oi = 0U;
    for (size_t i = 0; src[i]; i++) {
        if (src[i] == '\\' && src[i + 1]) {
            i++;
            if (src[i] == 'n') out[oi++] = '\n';
            else if (src[i] == 'r') out[oi++] = '\r';
            else out[oi++] = src[i];
        } else {
            out[oi++] = src[i];
        }
    }
    out[oi] = '\0';
    free(line);
    return out;
}

#if defined(_MSC_VER)
#define NC_PROVIDE_TLS __declspec(thread)
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define NC_PROVIDE_TLS _Thread_local
#else
#define NC_PROVIDE_TLS __thread
#endif

static NC_PROVIDE_TLS int nc_fakeclock_active = 0;
static NC_PROVIDE_TLS int64_t nc_fakeclock_ms = 1700000000000LL;
static inline void nc_fakeclock_enable(void) {
    if (nc_fakeclock_active == 0) nc_fakeclock_ms = 1700000000000LL;
    nc_fakeclock_active++;
}
static inline void nc_fakeclock_disable(void) {
    if (nc_fakeclock_active > 0) nc_fakeclock_active--;
}
static inline void nc_fakeclock_set(int64_t ms) {
    nc_fakeclock_ms = ms;
}
static inline void nc_fakeclock_advance(int64_t delta_ms) {
    nc_fakeclock_ms += delta_ms;
}

static inline int64_t nc_clock_now_ms(void) {
    if (nc_fakeclock_active > 0) {
        return nc_fakeclock_ms;
    }
    if (nc_mock_clock_now_ms_fn != NULL) {
        return nc_mock_clock_now_ms_fn(nc_mock_clock_now_ms_env);
    }
    char* rep = nc_trace_replay_next("CLOCK");
    if (rep) {
        int64_t rv = (int64_t)strtoll(rep, NULL, 10);
        free(rep);
        return rv;
    }
    int64_t now_ms = 0;
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER uli;
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    uint64_t ticks = (uint64_t)uli.QuadPart;
    if (ticks >= 116444736000000000ULL) {
        now_ms = (int64_t)((ticks - 116444736000000000ULL) / 10000ULL);
    }
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
        now_ms = (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
    }
#endif
    char buf[32];
    snprintf(buf, sizeof(buf), "%lld", (long long)now_ms);
    nc_trace_record_line("CLOCK", buf);
    return now_ms;
}

static inline void nc_sleep_ms(int64_t ms) {
    if (ms <= 0) return;
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = (time_t)(ms / 1000);
    ts.tv_nsec = (long)((ms % 1000) * 1000000L);
    nanosleep(&ts, NULL);
#endif
}

static inline void nc_contract_fail(const char* kind, const char* fn_name, const char* expr, int line) {
#ifdef NC_HARDENED
    (void)kind; (void)fn_name; (void)expr; (void)line;
    fprintf(stderr, "NC CONTRACT FAILURE\n");
#else
    fprintf(stderr, "NC CONTRACT FAILURE [%s] in %s (line %d): %s\n", kind, fn_name, line, expr);
    nc_print_stacktrace();
#endif
    exit(101);
}

static void (*nc_assert_fail_hook)(const char*) = NULL;

static inline void nc_assert_fail(const char* msg) {
    if (nc_assert_fail_hook) {
        nc_assert_fail_hook(msg);
        return;
    }
    fprintf(stderr, "NC ASSERTION FAILURE: %s\n", msg ? msg : "assertion failed");
    exit(105);
}

static inline void nc_assert(bool cond) {
    if (!cond) nc_assert_fail("assert(false) failed");
}

static inline void nc_assert_eq(int64_t a, int64_t b) {
    if (a != b) {
        char buf[128];
        snprintf(buf, sizeof(buf), "assert_eq failed: %lld != %lld", (long long)a, (long long)b);
        nc_assert_fail(buf);
    }
}

static inline void nc_assert_str_eq(nc_str a, nc_str b) {
    const char* sa = a ? a : "";
    const char* sb = b ? b : "";
    if (strcmp(sa, sb) != 0) {
        char buf[256];
        snprintf(buf, sizeof(buf), "assert_str_eq failed: '%s' != '%s'", sa, sb);
        nc_assert_fail(buf);
    }
}

static inline void nc_oom(void);

/* Length of the well-formed UTF-8 sequence at `s` (RFC 3629), or 0. `s` ends with NUL. */
static inline size_t nc_jx_utf8_len(const unsigned char* s) {
    unsigned char a = s[0];
    unsigned char lo = 0x80u, hi = 0xBFu;
    size_t n, i;
    if (a < 0x80u) return 1u;
    if (a >= 0xC2u && a <= 0xDFu) n = 2u;
    else if (a >= 0xE0u && a <= 0xEFu) n = 3u;
    else if (a >= 0xF0u && a <= 0xF4u) n = 4u;
    else return 0u;
    if (a == 0xE0u) lo = 0xA0u;      /* overlong */
    else if (a == 0xEDu) hi = 0x9Fu; /* surrogates */
    else if (a == 0xF0u) lo = 0x90u; /* overlong */
    else if (a == 0xF4u) hi = 0x8Fu; /* above U+10FFFF */
    if (s[1] < lo || s[1] > hi) return 0u;
    for (i = 2u; i < n; i++) {
        if (s[i] < 0x80u || s[i] > 0xBFu) return 0u;
    }
    return n;
}

/* The bytes of `s` as the inside of a JSON string: quotes, backslashes and control characters
 * escaped, and each byte that is not part of valid UTF-8 replaced with U+FFFD, since JSON text
 * must be UTF-8. The result is as long as `s` only if nothing changed. */
static inline size_t nc_jx_escape_len(const char* s) {
    const unsigned char* p = (const unsigned char*)s;
    size_t n = 0;
    if (!s) return 0;
    while (*p) {
        unsigned char c = *p;
        if (c >= 0x80u) {
            size_t k = nc_jx_utf8_len(p);
            n += k ? k : 3u;
            p += k ? k : 1u;
            continue;
        }
        if (c == '"' || c == '\\' || c == '\b' || c == '\f' || c == '\n' || c == '\r' || c == '\t') n += 2u;
        else n += (c < 0x20u) ? 6u : 1u;
        p++;
    }
    return n;
}

/* Writes nc_jx_escape_len(s) bytes and no NUL. */
static inline size_t nc_jx_escape_into(const char* s, char* out) {
    static const char nc_jx_hex[] = "0123456789abcdef";
    const unsigned char* p = (const unsigned char*)s;
    size_t j = 0;
    if (!s) return 0;
    while (*p) {
        unsigned char c = *p;
        if (c >= 0x80u) {
            size_t k = nc_jx_utf8_len(p);
            memcpy(out + j, k ? (const char*)p : "\xEF\xBF\xBD", k ? k : 3u);
            j += k ? k : 3u;
            p += k ? k : 1u;
            continue;
        }
        p++;
        switch (c) {
            case '"':  out[j++] = '\\'; out[j++] = '"';  break;
            case '\\': out[j++] = '\\'; out[j++] = '\\'; break;
            case '\b': out[j++] = '\\'; out[j++] = 'b';  break;
            case '\f': out[j++] = '\\'; out[j++] = 'f';  break;
            case '\n': out[j++] = '\\'; out[j++] = 'n';  break;
            case '\r': out[j++] = '\\'; out[j++] = 'r';  break;
            case '\t': out[j++] = '\\'; out[j++] = 't';  break;
            default:
                if (c < 0x20u) {
                    out[j++] = '\\'; out[j++] = 'u'; out[j++] = '0'; out[j++] = '0';
                    out[j++] = nc_jx_hex[(c >> 4) & 0x0Fu];
                    out[j++] = nc_jx_hex[c & 0x0Fu];
                } else {
                    out[j++] = (char)c;
                }
                break;
        }
    }
    return j;
}

/* String & JSON stdlib helpers */
static inline size_t nc_str_len_fast(nc_str s) {
    if (!s) return 0U;
    if (nc_str_is_static(s)) return strlen(s);
    return (size_t)nc_str_len(s);
}

static inline char* nc_str_own_cap(char* ptr, size_t len, size_t cap);
static inline nc_str nc_str_concat(nc_str a, nc_str b) {
    const char* sa = a ? a : "";
    const char* sb = b ? b : "";
    size_t la = nc_str_len_fast(sa);
    size_t lb = nc_str_len_fast(sb);
    size_t total = la + lb;
    char* out = (char*)malloc(total + 1U);
    if (!out) nc_oom();
    memcpy(out, sa, la);
    memcpy(out + la, sb, lb + 1U);
    return nc_str_own_cap(out, total, total + 1U);
}

static inline char* nc_str_own_cap(char* ptr, size_t len, size_t cap) {
    if (!ptr) return NULL;
    nc_str_rc_shard* sh = nc_str_rc_shard_of((uintptr_t)ptr);
    nc_str_rc_lock(sh);
    if (sh->cap == 0U || (sh->used + 1U) * 10U >= sh->cap * 7U) {
        nc_str_rc_grow(sh);
    }
    size_t mask = sh->cap - 1U;
    uintptr_t key = (uintptr_t)ptr;
    size_t idx = nc_str_rc_hash(key) & mask;
    size_t first_tomb = sh->cap;
    while (sh->tab[idx].state != 0U) {
        if (sh->tab[idx].state == 1U && sh->tab[idx].ptr == key) {
            sh->tab[idx].rc++;
            sh->tab[idx].len = len;
            sh->tab[idx].cap = cap;
            nc_str_rc_bump_len_gen(sh);
            nc_str_rc_unlock(sh);
            return ptr;
        }
        if (sh->tab[idx].state == 2U && first_tomb == sh->cap) {
            first_tomb = idx;
        }
        idx = (idx + 1U) & mask;
    }
    size_t ins = (first_tomb != sh->cap) ? first_tomb : idx;
    if (sh->tab[ins].state == 0U) sh->used++;
    sh->tab[ins].ptr = key;
    sh->tab[ins].rc = 1U;
    sh->tab[ins].len = len;
    sh->tab[ins].cap = cap;
    sh->tab[ins].secret = false;
    sh->tab[ins].state = 1U;
    nc_str_rc_live_add(sh, 1);
    if (nc_str_rc_mt) nc_str_rc_bump_len_gen(sh);
    nc_str_rc_unlock(sh);
    return ptr;
}

static inline int64_t nc_backtrace_depth(void) {
#if defined(NC_NO_FRAMES)
    return 0;
#else
    if (nc_frame_top <= 0) return 0;
    return (int64_t)(nc_frame_top < NC_MAX_FRAMES ? nc_frame_top : NC_MAX_FRAMES);
#endif
}

static inline nc_str nc_backtrace_capture(void) {
#if defined(NC_NO_FRAMES)
    return "";
#else
    int n = nc_frame_top < NC_MAX_FRAMES ? nc_frame_top : NC_MAX_FRAMES;
    if (n <= 0) return "";
    size_t total = 0U;
    for (int i = n - 1; i >= 0; i--) {
        const char* fn = nc_frames[i].fn ? nc_frames[i].fn : "<unknown>";
        const char* file = nc_frames[i].file ? nc_frames[i].file : "<unknown>";
        int needed = snprintf(NULL, 0, "  at %s (%s:%d)\n", fn, file, nc_frames[i].line);
        if (needed > 0) total += (size_t)needed;
    }
    char* out = (char*)malloc(total + 1U);
    if (!out) nc_oom();
    size_t pos = 0U;
    for (int i = n - 1; i >= 0; i--) {
        const char* fn = nc_frames[i].fn ? nc_frames[i].fn : "<unknown>";
        const char* file = nc_frames[i].file ? nc_frames[i].file : "<unknown>";
        int written = snprintf(out + pos, (total + 1U) - pos, "  at %s (%s:%d)\n", fn, file, nc_frames[i].line);
        if (written > 0) {
            size_t step = (size_t)written;
            if (step > total - pos) step = total - pos;
            pos += step;
        }
    }
    out[pos] = '\0';
    return nc_str_own_cap(out, pos, total + 1U);
#endif
}

static inline nc_str nc_str_context(nc_str msg, nc_str err) {
    const char* sm = msg ? msg : "";
    const char* se = err ? err : "";
    size_t lm = strlen(sm);
    size_t le = strlen(se);
    size_t total = lm + 2U + le;
    char* out = (char*)malloc(total + 1U);
    if (!out) nc_oom();
    memcpy(out, sm, lm);
    out[lm] = ':';
    out[lm + 1U] = ' ';
    memcpy(out + lm + 2U, se, le + 1U);
    return nc_str_own_cap(out, total, total + 1U);
}

static inline size_t nc_str_next_cap(size_t current, size_t needed) {
    size_t cap = current < 64U ? 64U : current;
    while (cap < needed) {
        if (cap > ((size_t)-1) / 2U) {
            cap = needed;
            break;
        }
        cap *= 2U;
    }
    return cap;
}

/* Consuming concat: takes ownership of `a` (caller must NOT call nc_str_dec(a) afterwards).
 * Reuses/doubles `a`'s buffer in O(1) amortized time when `a` is uniquely owned and `a != b`. */
static inline nc_str nc_str_concat_take(nc_str a, nc_str b) {
    const char* sb = b ? b : "";
    size_t lb = nc_str_len_fast(sb);
    if (!nc_str_rc_mt && a && a != b && (uintptr_t)a == nc_str_cc_ptr) {
        size_t la = nc_str_cc_len;
        if (la + lb + 1U <= nc_str_cc_cap) {
            memcpy((char*)a + la, sb, lb + 1U);
            nc_str_cc_len = la + lb;
            return a;
        }
        nc_str_cc_flush();
    }
    if (a && a != b) {
        nc_str_rc_shard* sh = nc_str_rc_shard_of((uintptr_t)a);
        if (nc_str_rc_live_fast(sh) > 0) {
            size_t la = 0U;
            size_t cap = 0U;
            bool unique = false;
            nc_str_rc_lock(sh);
            if (sh->cap > 0U) {
                size_t mask = sh->cap - 1U;
                uintptr_t key = (uintptr_t)a;
                size_t idx = nc_str_rc_hash(key) & mask;
                while (sh->tab[idx].state != 0U) {
                    if (sh->tab[idx].state == 1U && sh->tab[idx].ptr == key) {
                        /* realloc could free the old bytes without clearing them */
                        if (sh->tab[idx].rc == 1U && !sh->tab[idx].secret) {
                            unique = true;
                            la = sh->tab[idx].cap > 0U ? sh->tab[idx].len : strlen(a);
                            cap = sh->tab[idx].cap;
                            if (cap > 0U && la + lb + 1U <= cap) {
                                memcpy((char*)a + la, sb, lb + 1U);
                                sh->tab[idx].len = la + lb;
                                if (!nc_str_rc_mt) {
                                    nc_str_cc_flush();
                                    nc_str_cc_ptr = key;
                                    nc_str_cc_len = la + lb;
                                    nc_str_cc_cap = cap;
                                    nc_str_cc_sh = sh;
                                    nc_str_cc_idx = idx;
                                } else {
                                    nc_str_rc_bump_len_gen(sh);
                                }
                                nc_str_rc_unlock(sh);
                                return a;
                            }
                            /* Remove old table entry before realloc so moved pointers re-hash cleanly. */
                            if (!nc_str_rc_mt && nc_str_cc_ptr == key) {
                                nc_str_cc_ptr = 0U;
                                nc_str_cc_sh = NULL;
                            }
                            nc_str_rc_erase_at(sh, idx, mask);
                            nc_str_rc_bump_len_gen(sh);
                            nc_str_rc_live_add(sh, -1);
                        }
                        break;
                    }
                    idx = (idx + 1U) & mask;
                }
            }
            nc_str_rc_unlock(sh);
            if (unique) {
                size_t needed = la + lb + 1U;
                size_t new_cap = nc_str_next_cap(cap, needed);
                char* grown = (char*)realloc((char*)a, new_cap);
                if (!grown) nc_oom();
                memcpy(grown + la, sb, lb + 1U);
                return nc_str_own_cap(grown, la + lb, new_cap);
            }
        }
    }
    const char* sa = a ? a : "";
    size_t la = nc_str_len_fast(sa);
    size_t needed = la + lb + 1U;
    size_t new_cap = nc_str_next_cap(0U, needed);
    char* out = (char*)malloc(new_cap);
    if (!out) nc_oom();
    memcpy(out, sa, la);
    memcpy(out + la, sb, lb + 1U);
    nc_str_dec(a);
    return nc_str_own_cap(out, la + lb, new_cap);
}

/* Zero-hash-lookup, length/capacity-headered string builder (strict ISO C99).
 * Separate from magic-checked `nc_strbuf` so existing `nc_strbuf` and `nc_str`
 * ABIs remain 100% intact. `nc_strbuf_t_reserve` and `nc_strbuf_t_free` carry
 * the `_t_` infix because `nc_strbuf_reserve`/`nc_strbuf_free` already exist
 * for `nc_strbuf*` in C99 (no function overloading). */
typedef struct {
    char* data;
    size_t len;
    size_t cap;
} nc_strbuf_t;

static inline void nc_strbuf_init(nc_strbuf_t* sb) {
    if (!sb) return;
    sb->data = NULL;
    sb->len = 0U;
    sb->cap = 0U;
}

static inline int nc_strbuf_t_reserve(nc_strbuf_t* sb, size_t extra) {
    if (!sb) return -1;
    if (extra > SIZE_MAX - sb->len) return -1;
    size_t need = sb->len + extra;
    if (need == SIZE_MAX) return -1;
    size_t req = need + 1U;
    if (req <= sb->cap) return 0;
    size_t new_cap = (sb->cap == 0U) ? 64U : sb->cap;
    while (new_cap < req) {
        if (new_cap > SIZE_MAX / 2U) {
            new_cap = req;
            break;
        }
        new_cap *= 2U;
    }
    if (new_cap < req) return -1;
    char* next = (char*)realloc(sb->data, new_cap);
    if (!next) return -1;
    sb->data = next;
    sb->cap = new_cap;
    if (sb->len == 0U) sb->data[0] = '\0';
    return 0;
}

static inline int nc_strbuf_append_len(nc_strbuf_t* sb, const char* src, size_t n) {
    if (!sb) return -1;
    if (n == 0U) return 0;
    if (!src) return -1;
    if (nc_strbuf_t_reserve(sb, n) != 0) return -1;
    memcpy(sb->data + sb->len, src, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
    return 0;
}

static inline int nc_strbuf_append(nc_strbuf_t* sb, const char* src) {
    if (!sb) return -1;
    if (!src) return 0;
    return nc_strbuf_append_len(sb, src, strlen(src));
}

static inline void nc_strbuf_t_append_lit(nc_strbuf_t* sb, const char* lit, size_t n) {
    if (!sb || n == 0U) return;
    if (sb->cap - sb->len <= n) {
        if (nc_strbuf_t_reserve(sb, n) != 0) return;
    }
    memcpy(sb->data + sb->len, lit, n + 1U);
    sb->len += n;
}

/* Transfers ownership of sb->data directly into the nc_str RC table (zero-copy)
 * via nc_str_own_cap, resetting sb to empty. Returns "" if sb is NULL or empty
 * (freeing any reserved empty buffer). */
static inline nc_str nc_strbuf_finish(nc_strbuf_t* sb) {
    if (!sb) return "";
    if (!sb->data || sb->len == 0U) {
        free(sb->data);
        sb->data = NULL;
        sb->len = 0U;
        sb->cap = 0U;
        return "";
    }
    char* owned = sb->data;
    size_t len = sb->len;
    size_t cap = sb->cap;
    owned[len] = '\0';
    sb->data = NULL;
    sb->len = 0U;
    sb->cap = 0U;
    return nc_str_own_cap(owned, len, cap);
}

static inline void nc_strbuf_t_free(nc_strbuf_t* sb) {
    if (!sb) return;
    free(sb->data);
    sb->data = NULL;
    sb->len = 0U;
    sb->cap = 0U;
}

/* Safe opaque-handle wrappers for language-level StrBuf (nc_strbuf_t). */
static inline int64_t nc_sb_new(void) {
    nc_strbuf_t* sb = (nc_strbuf_t*)malloc(sizeof(nc_strbuf_t));
    if (!sb) return 0;
    nc_strbuf_init(sb);
    return (int64_t)(uintptr_t)sb;
}

static inline int64_t nc_sb_with_cap(int64_t cap) {
    nc_strbuf_t* sb = (nc_strbuf_t*)malloc(sizeof(nc_strbuf_t));
    if (!sb) return 0;
    nc_strbuf_init(sb);
    if (cap > 0) {
        (void)nc_strbuf_t_reserve(sb, (size_t)cap);
    }
    return (int64_t)(uintptr_t)sb;
}

static inline void nc_sb_reserve(int64_t h, int64_t extra) {
    if (h == 0 || extra <= 0) return;
    nc_strbuf_t* sb = (nc_strbuf_t*)(uintptr_t)h;
    (void)nc_strbuf_t_reserve(sb, (size_t)extra);
}

static inline void nc_sb_append(int64_t h, nc_str s) {
    if (h == 0 || !s) return;
    nc_strbuf_t* sb = (nc_strbuf_t*)(uintptr_t)h;
    size_t n = nc_str_len_fast(s);
    if (n == 0U) return;
    (void)nc_strbuf_append_len(sb, s, n);
}

static inline void nc_sb_append_lit(int64_t h, const char* lit, size_t n) {
    if (h == 0 || n == 0U) return;
    nc_strbuf_t* sb = (nc_strbuf_t*)(uintptr_t)h;
    if (sb->cap - sb->len <= n) {
        if (nc_strbuf_t_reserve(sb, n) != 0) return;
    }
    memcpy(sb->data + sb->len, lit, n + 1U);
    sb->len += n;
}

static inline void nc_sb_append_i64(int64_t h, int64_t v) {
    if (h == 0) return;
    nc_strbuf_t* sb = (nc_strbuf_t*)(uintptr_t)h;
    char tmp[32];
    size_t pos = sizeof(tmp);
    uint64_t u = (v < 0) ? (0U - (uint64_t)v) : (uint64_t)v;
    do {
        tmp[--pos] = (char)('0' + (u % 10U));
        u /= 10U;
    } while (u != 0U);
    if (v < 0) tmp[--pos] = '-';
    (void)nc_strbuf_append_len(sb, tmp + pos, sizeof(tmp) - pos);
}

static inline int64_t nc_sb_len(int64_t h) {
    if (h == 0) return 0;
    const nc_strbuf_t* sb = (const nc_strbuf_t*)(uintptr_t)h;
    return (int64_t)sb->len;
}

static inline void nc_sb_reset(int64_t h) {
    if (h == 0) return;
    nc_strbuf_t* sb = (nc_strbuf_t*)(uintptr_t)h;
    sb->len = 0U;
    if (sb->data) sb->data[0] = '\0';
}

static inline nc_str nc_sb_finish(int64_t h) {
    if (h == 0) return "";
    nc_strbuf_t* sb = (nc_strbuf_t*)(uintptr_t)h;
    return nc_strbuf_finish(sb);
}

static inline void nc_sb_free(int64_t h) {
    if (h == 0) return;
    nc_strbuf_t* sb = (nc_strbuf_t*)(uintptr_t)h;
    nc_strbuf_t_free(sb);
    free(sb);
}

static inline const char* nc_str_find_needle(const char* p, const char* end,
                                                 const char* needle, size_t nlen);

static inline bool nc_str_contains(nc_str hay, nc_str needle) {
    if (!hay || !needle) return false;
    if (needle[0] == '\0') return true;
    if (needle[1] == '\0') return strchr(hay, (int)(unsigned char)needle[0]) != NULL;
    size_t nlen = nc_str_len_fast(needle);
    size_t hlen = nc_str_len_fast(hay);
    if (hlen < nlen) return false;
    return nc_str_find_needle(hay, hay + hlen, needle, nlen) != NULL;
}

static inline nc_str nc_str_trim(nc_str s) {
    if (!s) return "";
    size_t slen = nc_str_len_fast(s);
    const char* start = s;
    const char* end = s + slen;
    while (start < end && (*start == ' ' || *start == '\t' || *start == '\n' || *start == '\r')) start++;
    while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\n' || end[-1] == '\r')) end--;
    size_t n = (size_t)(end - start);
    char* out = (char*)malloc(n + 1);
    if (!out) nc_oom();
    memcpy(out, start, n);
    out[n] = '\0';
    return nc_str_own(out);
}

static inline bool nc_str_eq(nc_str a, nc_str b) {
    if (a == b) return true;
    if (!a || !b) return false;
    return strcmp(a, b) == 0;
}

static inline bool nc_str_starts_with(nc_str s, nc_str prefix) {
    if (!s || !prefix) return false;
    size_t plen = nc_str_len_fast(prefix);
    size_t slen = nc_str_len_fast(s);
    if (slen < plen) return false;
    return memcmp(s, prefix, plen) == 0;
}

static inline nc_str nc_str_slice(nc_str s, int64_t start, int64_t end) {
    if (!s) return "";
    int64_t slen = (int64_t)nc_str_len_fast(s);
    if (start < 0) start = 0;
    if (end > slen) end = slen;
    if (start >= end) return "";
    size_t n = (size_t)(end - start);
    char* out = (char*)malloc(n + 1);
    if (!out) nc_oom();
    memcpy(out, s + start, n);
    out[n] = '\0';
    return nc_str_own(out);
}

static int nc_g_argc = 0;
static char** nc_g_argv = NULL;

static inline void nc_init_args(int argc, char** argv) {
    nc_g_argc = argc;
    nc_g_argv = argv;
}

static inline int64_t nc_args_len(void) {
    return (int64_t)nc_g_argc;
}

#if defined(__AVX2__)
#include <immintrin.h>
#elif defined(__SSE2__)
#include <emmintrin.h>
#endif

static inline const char* nc_str_find_needle(const char* p, const char* end,
                                                 const char* needle, size_t nlen) {
    if (nlen == 0U) return p;
    if (!p || !end || end <= p) return NULL;
    size_t hlen = (size_t)(end - p);
    if (hlen < nlen) return NULL;
    unsigned char first = (unsigned char)needle[0];
    if (nlen == 1U) {
        return (const char*)memchr(p, (int)first, hlen);
    }
    unsigned char last = (unsigned char)needle[nlen - 1U];
    size_t mid_idx = nlen / 2U;
    unsigned char mid = (unsigned char)needle[mid_idx];
    const char* limit = p + (hlen - nlen + 1U);
    const char* cur = p;
#if defined(__AVX2__)
    if ((size_t)(limit - cur) >= 32U) {
        const __m256i v_first256 = _mm256_set1_epi8((char)first);
        const __m256i v_last256 = _mm256_set1_epi8((char)last);
        const size_t last_off256 = nlen - 1U;
        while ((size_t)(limit - cur) >= 32U) {
            __m256i b_first = _mm256_loadu_si256((const __m256i*)(const void*)cur);
            __m256i b_last = _mm256_loadu_si256((const __m256i*)(const void*)(cur + last_off256));
            __m256i eq = _mm256_and_si256(_mm256_cmpeq_epi8(b_first, v_first256),
                                          _mm256_cmpeq_epi8(b_last, v_last256));
            unsigned int mask = (unsigned int)_mm256_movemask_epi8(eq);
            while (mask != 0U) {
#if defined(__GNUC__) || defined(__clang__)
                int bit = __builtin_ctz(mask);
#else
                int bit = 0;
                while (((mask >> bit) & 1U) == 0U) bit++;
#endif
                const char* hit = cur + bit;
                if (nlen == 2U) return hit;
                if ((unsigned char)hit[mid_idx] == mid) {
                    if (nlen == 3U || memcmp(hit + 1, needle + 1, nlen - 2U) == 0) {
                        return hit;
                    }
                }
                mask &= mask - 1U;
            }
            cur += 32;
        }
    }
#endif
#if defined(__SSE2__)
    if ((size_t)(limit - cur) >= 16U) {
        const __m128i v_first = _mm_set1_epi8((char)first);
        const __m128i v_last = _mm_set1_epi8((char)last);
        const size_t last_off = nlen - 1U;
        while ((size_t)(limit - cur) >= 16U) {
            __m128i b_first = _mm_loadu_si128((const __m128i*)(const void*)cur);
            __m128i b_last = _mm_loadu_si128((const __m128i*)(const void*)(cur + last_off));
            __m128i eq = _mm_and_si128(_mm_cmpeq_epi8(b_first, v_first),
                                       _mm_cmpeq_epi8(b_last, v_last));
            unsigned int mask = (unsigned int)_mm_movemask_epi8(eq);
            while (mask != 0U) {
#if defined(__GNUC__) || defined(__clang__)
                int bit = __builtin_ctz(mask);
#else
                int bit = 0;
                while (((mask >> bit) & 1U) == 0U) bit++;
#endif
                const char* hit = cur + bit;
                if (nlen == 2U) return hit;
                if ((unsigned char)hit[mid_idx] == mid) {
                    if (nlen == 3U || memcmp(hit + 1, needle + 1, nlen - 2U) == 0) {
                        return hit;
                    }
                }
                mask &= mask - 1U;
            }
            cur += 16;
        }
    }
#endif
    while (cur < limit) {
        const char* hit = (const char*)memchr(cur, (int)first, (size_t)(limit - cur));
        if (!hit) return NULL;
        if ((unsigned char)hit[nlen - 1U] == last) {
            if (nlen == 2U) return hit;
            if ((unsigned char)hit[mid_idx] == mid) {
                if (nlen == 3U || memcmp(hit + 1, needle + 1, nlen - 2U) == 0) {
                    return hit;
                }
            }
        }
        cur = hit + 1;
    }
    return NULL;
}

static inline nc_str nc_str_replace(nc_str s, nc_str from, nc_str to) {
    const char* src = s ? s : "";
    const char* needle = from ? from : "";
    const char* repl = to ? to : "";
    size_t nlen = nc_str_len_fast(needle);
    size_t slen = nc_str_len_fast(src);
    if (nlen == 0) {
        char* copy = (char*)malloc(slen + 1);
        if (!copy) nc_oom();
        memcpy(copy, src, slen + 1);
        return nc_str_own(copy);
    }
    size_t rlen = nc_str_len_fast(repl);
    const char* end = src + slen;
    /* Single-pass fast path when replacement length equals needle length:
       out_len == slen is already known without a counting pass. */
    if (rlen == nlen) {
        char* out = (char*)malloc(slen + 1);
        if (!out) nc_oom();
        memcpy(out, src, slen + 1);
        const char* scan = src;
        const char* hit = NULL;
        while ((hit = nc_str_find_needle(scan, end, needle, nlen)) != NULL) {
            memcpy(out + (size_t)(hit - src), repl, nlen);
            scan = hit + nlen;
        }
        return nc_str_own(out);
    }
    /* General case (rlen != nlen): single search pass caching match offsets
       on the stack (up to 64 matches) with heap fallback for larger counts. */
    size_t stack_offs[64];
    size_t* offs = stack_offs;
    size_t cap = 64;
    size_t count = 0;
    const char* scan = src;
    const char* hit = NULL;
    while ((hit = nc_str_find_needle(scan, end, needle, nlen)) != NULL) {
        if (count == cap) {
            size_t new_cap = cap * 2;
            size_t* next = NULL;
            if (offs == stack_offs) {
                next = (size_t*)malloc(new_cap * sizeof(size_t));
                if (!next) nc_oom();
                memcpy(next, stack_offs, count * sizeof(size_t));
            } else {
                next = (size_t*)realloc(offs, new_cap * sizeof(size_t));
                if (!next) {
                    free(offs);
                    nc_oom();
                }
            }
            offs = next;
            cap = new_cap;
        }
        offs[count++] = (size_t)(hit - src);
        scan = hit + nlen;
    }
    if (count == 0) {
        char* copy = (char*)malloc(slen + 1);
        if (!copy) nc_oom();
        memcpy(copy, src, slen + 1);
        return nc_str_own(copy);
    }
    size_t out_len = (rlen >= nlen)
        ? slen + count * (rlen - nlen)
        : slen - count * (nlen - rlen);
    char* out = (char*)malloc(out_len + 1);
    if (!out) {
        if (offs != stack_offs) free(offs);
        nc_oom();
    }
    char* dst = out;
    size_t pos = 0;
    for (size_t i = 0; i < count; i++) {
        size_t off = offs[i];
        size_t chunk = off - pos;
        if (chunk > 0) {
            memcpy(dst, src + pos, chunk);
            dst += chunk;
        }
        if (rlen > 0) {
            memcpy(dst, repl, rlen);
            dst += rlen;
        }
        pos = off + nlen;
    }
    memcpy(dst, src + pos, (slen - pos) + 1);
    if (offs != stack_offs) free(offs);
    return nc_str_own(out);
}

static inline nc_str nc_path_join(nc_str a, nc_str b) {
    const char* sa = a ? a : "";
    const char* sb = b ? b : "";
    size_t la = nc_str_len_fast(sa);
    size_t lb = nc_str_len_fast(sb);
    while (la > 0 && (sa[la - 1] == '/' || sa[la - 1] == '\\')) la--;
    while (*sb == '/' || *sb == '\\') { sb++; lb--; }
    if (la == 0) {
        char* out = (char*)malloc(lb + 1);
        if (!out) nc_oom();
        memcpy(out, sb, lb + 1);
        return nc_str_own(out);
    }
    if (lb == 0) {
        char* out = (char*)malloc(la + 1);
        if (!out) nc_oom();
        memcpy(out, sa, la);
        out[la] = '\0';
        return nc_str_own(out);
    }
    char sep = '/';
#ifdef _WIN32
    if (strchr(sa, '\\') != NULL) sep = '\\';
#endif
    char* out = (char*)malloc(la + 1 + lb + 1);
    if (!out) nc_oom();
    memcpy(out, sa, la);
    out[la] = sep;
    memcpy(out + la + 1, sb, lb + 1);
    return nc_str_own(out);
}

static inline char* nc_raw_stdin_read_line(void) {
    size_t cap = 256;
    size_t len = 0;
    char* buf = (char*)malloc(cap);
    if (!buf) nc_oom();
    int ch;
    while ((ch = fgetc(stdin)) != EOF) {
        if (ch == '\n') break;
        if (len + 2 >= cap) {
            cap *= 2;
            char* nb = (char*)realloc(buf, cap);
            if (!nb) { free(buf); nc_oom(); }
            buf = nb;
        }
        buf[len++] = (char)ch;
    }
    if (ch == EOF && len == 0) {
        free(buf);
        return NULL;
    }
    while (len > 0 && buf[len - 1] == '\r') len--;
    buf[len] = '\0';
    return nc_str_own(buf);
}

static inline nc_str nc_raw_args_get(int64_t idx) {
    if (idx < 0 || idx >= (int64_t)nc_g_argc || !nc_g_argv) return NULL;
    return nc_g_argv[idx];
}

static inline nc_str nc_i64_to_str(int64_t n) {
    char tmp[32];
    size_t pos = sizeof(tmp);
    tmp[--pos] = '\0';
    int neg = (n < 0);
    uint64_t u = neg ? ((uint64_t)(-(n + 1)) + 1ULL) : (uint64_t)n;
    do {
        tmp[--pos] = (char)('0' + (u % 10ULL));
        u /= 10ULL;
    } while (u != 0ULL);
    if (neg) tmp[--pos] = '-';
    size_t len = (sizeof(tmp) - 1U) - pos;
    char* buf = (char*)malloc(len + 1U);
    if (!buf) nc_oom();
    memcpy(buf, tmp + pos, len + 1U);
    return nc_str_own_cap(buf, len, len + 1U);
}

static inline nc_str nc_f64_to_str(double x) {
    char* buf = (char*)malloc(48);
    if (!buf) nc_oom();
    snprintf(buf, 48, "%.15g", x);
    return nc_str_own(buf);
}

static inline nc_str nc_f32_to_str(float x) {
    char* buf = (char*)malloc(32);
    if (!buf) nc_oom();
    snprintf(buf, 32, "%.7g", (double)x);
    return nc_str_own(buf);
}

static inline nc_str nc_raw_json_get(nc_str json, nc_str key) {
    if (!json || !key) return NULL;
    if (!nc_check_max_bytes(json, (size_t)NC_MAX_PARSE_BYTES, NULL)) return NULL;

    /* Build JSON-escaped quoted key pattern: "<escaped_key>" */
    size_t esc_len = 0u;
    const unsigned char* kp = (const unsigned char*)key;
    while (*kp) {
        unsigned char c = *kp++;
        if (c == '"' || c == '\\' || c == '\b' || c == '\f' || c == '\n' || c == '\r' || c == '\t') {
            esc_len += 2u;
        } else if (c < 0x20u) {
            esc_len += 6u;
        } else {
            esc_len += 1u;
        }
    }
    size_t pat_len = esc_len + 2u;
    char* pat = (char*)malloc(pat_len + 1u);
    if (!pat) nc_oom();
    size_t j = 0u;
    pat[j++] = '"';
    kp = (const unsigned char*)key;
    while (*kp) {
        unsigned char c = *kp++;
        switch (c) {
            case '"':  pat[j++] = '\\'; pat[j++] = '"';  break;
            case '\\': pat[j++] = '\\'; pat[j++] = '\\'; break;
            case '\b': pat[j++] = '\\'; pat[j++] = 'b';  break;
            case '\f': pat[j++] = '\\'; pat[j++] = 'f';  break;
            case '\n': pat[j++] = '\\'; pat[j++] = 'n';  break;
            case '\r': pat[j++] = '\\'; pat[j++] = 'r';  break;
            case '\t': pat[j++] = '\\'; pat[j++] = 't';  break;
            default:
                if (c < 0x20u) {
                    static const char hex[] = "0123456789abcdef";
                    pat[j++] = '\\';
                    pat[j++] = 'u';
                    pat[j++] = '0';
                    pat[j++] = '0';
                    pat[j++] = hex[(c >> 4) & 0xFu];
                    pat[j++] = hex[c & 0xFu];
                } else {
                    pat[j++] = (char)c;
                }
                break;
        }
    }
    pat[j++] = '"';
    pat[j] = '\0';

    const char* p = json;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '{') {
        free(pat);
        return NULL;
    }
    p++; /* enter top-level object (depth 1) */

    for (;;) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if (*p == '}' || *p == '\0') break;
        if (*p != '"') break;

        /* Scan top-level key token */
        const char* kstart = p;
        p++;
        while (*p && *p != '"') {
            if (*p == '\\') {
                if (!p[1]) { free(pat); return NULL; }
                p += 2;
            } else {
                p++;
            }
        }
        if (*p != '"') { free(pat); return NULL; }
        p++;
        size_t ktok_len = (size_t)(p - kstart);
        int matched = (ktok_len == pat_len && memcmp(kstart, pat, pat_len) == 0);

        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if (*p != ':') { free(pat); return NULL; }
        p++;
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;

        /* Scan value (either extract if matched, or skip to next top-level member) */
        const char* vstart = p;
        const char* vend = p;
        if (*p == '"') {
            p++;
            vstart = p;
            while (*p && *p != '"') {
                if (*p == '\\') {
                    if (!p[1]) { free(pat); return NULL; }
                    p += 2;
                } else {
                    p++;
                }
            }
            if (*p != '"') { free(pat); return NULL; }
            vend = p;
            p++; /* past closing quote */
        } else if (*p == '{' || *p == '[') {
            char stack[256];
            int sp = 0;
            int in_str = 0;
            while (*p) {
                if (in_str) {
                    if (*p == '\\') {
                        if (!p[1]) { free(pat); return NULL; }
                        p += 2;
                        continue;
                    }
                    if (*p == '"') in_str = 0;
                    p++;
                    continue;
                }
                if (*p == '"') { in_str = 1; p++; continue; }
                if (*p == '{' || *p == '[') {
                    if (sp >= (int)sizeof(stack)) { free(pat); return NULL; }
                    stack[sp++] = (*p == '{') ? '}' : ']';
                } else if (*p == '}' || *p == ']') {
                    if (sp == 0 || stack[--sp] != *p) { free(pat); return NULL; }
                    if (sp == 0) { p++; break; }
                }
                p++;
            }
            if (in_str || sp != 0) { free(pat); return NULL; }
            vend = p;
            if (vend == vstart) { free(pat); return NULL; }
        } else {
            while (*p && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') p++;
            vend = p;
            if (vend == vstart) { free(pat); return NULL; }
        }

        if (matched) {
            free(pat);
            size_t len = (size_t)(vend - vstart);
            char* out = (char*)malloc(len + 1u);
            if (!out) nc_oom();
            if (len > 0u) memcpy(out, vstart, len);
            out[len] = '\0';
            return nc_str_own(out);
        }

        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if (*p == ',') { p++; continue; }
        break;
    }

    free(pat);
    return NULL;
}

/* Net.Listen stdlib helper: accept one HTTP request on 127.0.0.1:port and respond 200 OK */
static inline char* nc_raw_http_serve_once(int64_t port, nc_str body) {
    if (port <= 0 || port > 65535) return NULL;
    nc_net_init();
    nc_sock_t sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd == NC_INVALID_SOCK) return NULL;
    int opt = 1;
    setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    addr.sin_port = htons((uint16_t)port);
    if (bind(sfd, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        nc_close_sock(sfd);
        return NULL;
    }
    if (listen(sfd, 4) != 0) {
        nc_close_sock(sfd);
        return NULL;
    }
    nc_sock_t cfd = accept(sfd, NULL, NULL);
    nc_close_sock(sfd);
    if (cfd == NC_INVALID_SOCK) return NULL;
    char req[1024];
    long rn = (long)recv(cfd, req, (nc_io_len_t)(sizeof(req) - 1), 0);
    if (rn <= 0) {
        nc_close_sock(cfd);
        return NULL;
    }
    req[rn] = '\0';
    char* sp1 = strchr(req, ' ');
    char* path_out = NULL;
    if (sp1) {
        char* pstart = sp1 + 1;
        char* sp2 = strchr(pstart, ' ');
        size_t plen = sp2 ? (size_t)(sp2 - pstart) : strlen(pstart);
        path_out = (char*)malloc(plen + 1);
        if (!path_out) { nc_close_sock(cfd); nc_oom(); }
        memcpy(path_out, pstart, plen);
        path_out[plen] = '\0';
    } else {
        path_out = (char*)malloc(2);
        if (!path_out) { nc_close_sock(cfd); nc_oom(); }
        strcpy(path_out, "/");
    }
    const char* b = body ? body : "";
    size_t blen = strlen(b);
    size_t rcap = blen + 160;
    char* resp = (char*)malloc(rcap);
    if (!resp) { free(path_out); nc_close_sock(cfd); nc_oom(); }
    int n = snprintf(resp, rcap,
        "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
        blen, b);
    if (n > 0) {
        size_t sent = 0;
        while (sent < (size_t)n) {
            long w = (long)send(cfd, resp + sent, (nc_io_len_t)((size_t)n - sent), 0);
            if (w <= 0) break;
            sent += (size_t)w;
        }
    }
    free(resp);
    nc_close_sock(cfd);
    return nc_str_own(path_out);
}

static inline int64_t nc_raw_http_serve_n(int64_t port, int64_t max_reqs, nc_str body) {
    if (port <= 0 || port > 65535 || max_reqs <= 0) return -1;
    nc_net_init();
    nc_sock_t sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd == NC_INVALID_SOCK) return -1;
    int opt = 1;
    setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    addr.sin_port = htons((uint16_t)port);
    if (bind(sfd, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        nc_close_sock(sfd);
        return -1;
    }
    if (listen(sfd, 16) != 0) {
        nc_close_sock(sfd);
        return -1;
    }
    const char* b = body ? body : "";
    size_t blen = strlen(b);
    size_t rcap = blen + 160;
    char* resp = (char*)malloc(rcap);
    if (!resp) { nc_close_sock(sfd); nc_oom(); }
    int rlen = snprintf(resp, rcap,
        "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
        blen, b);
    int64_t served = 0;
    while (served < max_reqs) {
        nc_sock_t cfd = accept(sfd, NULL, NULL);
        if (cfd == NC_INVALID_SOCK) break;
        char req[1024];
        long rn = (long)recv(cfd, req, (nc_io_len_t)(sizeof(req) - 1), 0);
        if (rn > 0 && rlen > 0) {
            size_t sent = 0;
            while (sent < (size_t)rlen) {
                long w = (long)send(cfd, resp + sent, (nc_io_len_t)((size_t)rlen - sent), 0);
                if (w <= 0) break;
                sent += (size_t)w;
            }
            served++;
        }
        nc_close_sock(cfd);
    }
    free(resp);
    nc_close_sock(sfd);
    return served;
}

static NC_COLD_NORETURN void nc_bounds_fail(int64_t idx, int64_t len) {
    fprintf(stderr, "NC BOUNDS FAILURE: index %lld out of bounds for vec of len %lld\n",
            (long long)idx, (long long)len);
    nc_print_stacktrace();
    exit(102);
}

static NC_COLD_NORETURN void nc_bytes_bounds_fail(int64_t idx, int64_t len) {
    fprintf(stderr, "NC BOUNDS FAILURE: index %lld out of bounds for bytes[%lld]\n",
            (long long)idx, (long long)len);
    exit(102);
}

static NC_COLD_NORETURN void nc_tensor_bounds_fail(const char* name, int64_t idx, int64_t dim) {
    fprintf(stderr, "NC BOUNDS FAILURE: index %lld out of bounds for tensor %s dimension %lld\n",
            (long long)idx, name ? name : "", (long long)dim);
    nc_print_stacktrace();
    exit(102);
}

static inline void nc_tensor_shape_fail(const char* name, int64_t expected, int64_t got) {
    fprintf(stderr, "NC BOUNDS FAILURE: tensor %s expects %lld elements, got %lld\n",
            name ? name : "", (long long)expected, (long long)got);
    nc_print_stacktrace();
    exit(102);
}

static inline void nc_tensor_axis_fail(int64_t axis, int64_t rank) {
    fprintf(stderr, "NC BOUNDS FAILURE: tensor axis %lld out of bounds for rank %lld\n",
            (long long)axis, (long long)rank);
    nc_print_stacktrace();
    exit(102);
}

static inline uint8_t nc_bytes_at(const uint8_t* data, int64_t len, int64_t idx) {
    if (idx < 0 || idx >= len) nc_bytes_bounds_fail(idx, len);
    return data[idx];
}

static inline void nc_bytes_set(uint8_t* data, int64_t len, int64_t idx, uint8_t v) {
    if (idx < 0 || idx >= len) nc_bytes_bounds_fail(idx, len);
    data[idx] = v;
}

static inline bool nc_bytes_eq(const uint8_t* a, const uint8_t* b, int64_t len) {
    volatile uint8_t diff = 0;
    for (int64_t i = 0; i < len; i++) {
        diff = (uint8_t)(diff | (uint8_t)(a[i] ^ b[i]));
    }
    return diff == 0;
}

/* Secret hygiene: constant-time memory equality and zeroize-on-drop */
static inline bool nc_ct_eq_mem(const void* a, const void* b, size_t len) {
    const uint8_t* pa = (const uint8_t*)a;
    const uint8_t* pb = (const uint8_t*)b;
    volatile uint8_t diff = 0;
    for (size_t i = 0; i < len; i++) {
        diff = (uint8_t)(diff | (uint8_t)(pa[i] ^ pb[i]));
    }
    return diff == 0;
}

static inline bool nc_ct_eq_str(nc_str a, nc_str b) {
    const uint8_t* sa = (const uint8_t*)(a ? a : "");
    const uint8_t* sb = (const uint8_t*)(b ? b : "");
    size_t la = strlen((const char*)sa);
    size_t lb = strlen((const char*)sb);
    size_t max_len = la > lb ? la : lb;
    volatile size_t diff = la ^ lb;
    for (size_t i = 0; i < max_len; i++) {
        uint8_t ba = i < la ? sa[i] : 0;
        uint8_t bb = i < lb ? sb[i] : 0;
        diff = diff | (size_t)(ba ^ bb);
    }
    return diff == 0;
}

static inline void nc_zeroize(void* ptr, size_t len) {
    if (!ptr || len == 0) return;
#ifdef _WIN32
    SecureZeroMemory(ptr, len);
#else
    volatile unsigned char* p = (volatile unsigned char*)ptr;
    while (len--) {
        *p++ = 0;
    }
#if defined(__GNUC__) || defined(__clang__)
    __asm__ __volatile__("" : : "r"(ptr) : "memory");
#endif
#endif
}

static inline void nc_secret_barrier(void* ptr, size_t len) {
    if (!ptr || len == 0) return;
#ifdef _MSC_VER
    volatile unsigned char* p = (volatile unsigned char*)ptr;
    (void)p;
    _ReadWriteBarrier();
#elif defined(__GNUC__) || defined(__clang__)
    (void)len;
    __asm__ __volatile__("" : : "r"(ptr) : "memory");
#else
    volatile unsigned char* p = (volatile unsigned char*)ptr;
    for (size_t i = 0; i < len; i++) {
        (void)p[i];
    }
#endif
}

/* OS CSPRNG helper (Crypto.Rng capability; never uses predictable rand()) */
static inline void nc_csprng_fail(const char* msg) {
    fprintf(stderr, "NC CSPRNG FAILURE: %s\n", msg ? msg : "entropy source unavailable");
    exit(107);
}

#ifndef NC_RT_USE_OBJ
NC_RT_API void nc_csprng_fill(uint8_t* buf, size_t len) {
    if (!buf || len == 0) return;
#ifdef _WIN32
    if (BCryptGenRandom(NULL, buf, (ULONG)len, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        nc_csprng_fail("BCryptGenRandom failed");
    }
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
    arc4random_buf(buf, len);
#elif defined(__linux__)
    size_t off = 0;
    while (off < len) {
        ssize_t n = getrandom(buf + off, len - off, 0);
        if (n > 0) {
            off += (size_t)n;
        } else {
            break;
        }
    }
    if (off < len) {
        FILE* fp = fopen("/dev/urandom", "rb");
        if (!fp) nc_csprng_fail("failed to open /dev/urandom");
        size_t got = fread(buf + off, 1, len - off, fp);
        fclose(fp);
        if (got != len - off) nc_csprng_fail("short read from /dev/urandom");
    }
#else
    FILE* fp = fopen("/dev/urandom", "rb");
    if (!fp) nc_csprng_fail("failed to open /dev/urandom");
    size_t got = fread(buf, 1, len, fp);
    fclose(fp);
    if (got != len) nc_csprng_fail("short read from /dev/urandom");
#endif
}
#else
NC_RT_API void nc_csprng_fill(uint8_t* buf, size_t len);
#endif

static inline uint64_t nc_raw_csprng_u64(void) {
    char* rep = nc_trace_replay_next("RNG");
    if (rep) {
        uint64_t rv = (uint64_t)strtoull(rep, NULL, 10);
        free(rep);
        return rv;
    }
    uint64_t v = 0;
    nc_csprng_fill((uint8_t*)&v, sizeof(v));
    char buf[32];
    snprintf(buf, sizeof(buf), "%llu", (unsigned long long)v);
    nc_trace_record_line("RNG", buf);
    return v;
}

static inline uint64_t nc_csprng_u64(void) {
    if (nc_mock_csprng_u64_fn != NULL) {
        return ((uint64_t (*)(void*))nc_mock_csprng_u64_fn)(nc_mock_csprng_u64_env);
    }
    return nc_raw_csprng_u64();
}

static inline void nc_oom(void) {
    fprintf(stderr, "NC OOM: allocation failed\n");
    exit(103);
}

/* Perceus-style Reference Counting header */
typedef struct {
    int64_t rc;
} nc_rc_hdr;

/* Perceus-style Reference Counting header for capturing closure environments */
typedef struct {
    int64_t rc;
    void (*drop)(void*);
} nc_closure_env_hdr;

static inline void nc_closure_env_inc(void* env) {
    if (env) (void)nc_rc_add(&((nc_closure_env_hdr*)env)->rc, 1);
}

static inline void nc_closure_env_dec(void* env) {
    if (!env) return;
    nc_closure_env_hdr* hdr = (nc_closure_env_hdr*)env;
    if (nc_rc_add(&hdr->rc, -1) == 0) {
        if (hdr->drop) hdr->drop(env);
        NC_COUNT_LIVE(-1);
        free(env);
    }
}

/* Release of recursive types. A buffer whose count reaches zero is linked into
   the releasing thread's list through its own header, so dropping allocates
   nothing and a tree of any depth uses a constant amount of C stack. */
typedef struct nc_drop_node {
    struct nc_drop_node* next;
    void (*destroy)(struct nc_drop_node*, struct nc_drop_node**);
} nc_drop_node;

static inline void nc_drop_drain(nc_drop_node** list) {
    while (*list) {
        nc_drop_node* node = *list;
        *list = node->next;
        node->destroy(node, list);
    }
}

/* ==, debug() and to_json() on recursive values recurse, so they stop here. */
#ifndef NC_MAX_VALUE_DEPTH
#define NC_MAX_VALUE_DEPTH 1000
#endif

static inline void nc_depth_fail(const char* what, int limit) {
    fprintf(stderr, "NC DEPTH FAILURE: %s: value nests deeper than %d levels\n", what, limit);
    exit(108);
}

/* A box holds a field or enum payload of a type that would otherwise contain
 * itself. The cell is never written after it is built. A NULL box reads as the
 * zero value, which is None for opt[T]. */
#define NC_BOX_ALWAYS(v) ((void)(v), 0)
#define NC_BOX_IS_NONE(v) (!(v).is_some)

#define NC_DECLARE_BOX(NAME) \
    typedef struct NAME##_buf NAME##_buf; \
    typedef NAME##_buf* NAME; \
    static inline NAME NAME##_inc(NAME b); \
    static inline void NAME##_release(NAME b, nc_drop_node** list); \
    static inline void NAME##_dec(NAME b);

/* NAME##_new takes over the reference held by v; NAME##_get only borrows. */
#define NC_DEFINE_BOX(NAME, T, T_RELEASE, IS_EMPTY) \
    struct NAME##_buf { \
        nc_drop_node drop; \
        int64_t rc; \
        T value; \
    }; \
    static inline NAME NAME##_new(T v) { \
        NAME b; \
        if (IS_EMPTY(v)) return NULL; \
        b = (NAME)malloc(sizeof(NAME##_buf)); \
        if (!b) nc_oom(); \
        b->rc = 1; \
        b->value = v; \
        NC_COUNT_LIVE(1); \
        return b; \
    } \
    static inline T NAME##_get(NAME b) { \
        T v; \
        if (b) return b->value; \
        memset(&v, 0, sizeof(v)); \
        return v; \
    } \
    static inline NAME NAME##_inc(NAME b) { \
        if (b) (void)nc_rc_add(&b->rc, 1); \
        return b; \
    } \
    static inline void NAME##_destroy(nc_drop_node* node, nc_drop_node** list) { \
        NAME b = (NAME)node; \
        T_RELEASE(b->value, list); \
        free(b); \
        NC_COUNT_LIVE(-1); \
    } \
    static inline void NAME##_release(NAME b, nc_drop_node** list) { \
        if (!b || nc_rc_add(&b->rc, -1) != 0) return; \
        b->drop.destroy = NAME##_destroy; \
        b->drop.next = *list; \
        *list = &b->drop; \
    } \
    static inline void NAME##_dec(NAME b) { \
        nc_drop_node* list = NULL; \
        NAME##_release(b, &list); \
        nc_drop_drain(&list); \
    }

/* Optional value template: opt[T] */
#define NC_DEFINE_OPT(NAME, T) \
    typedef struct { \
        bool is_some; \
        T value; \
    } NAME; \
    static inline NAME NAME##_some(T v) { \
        NAME o; o.is_some = true; o.value = v; return o; \
    } \
    static inline NAME NAME##_none(void) { \
        NAME o; memset(&o, 0, sizeof(o)); o.is_some = false; return o; \
    }

/* Opt-in Perceus-RC value-struct helpers for opt[T] when T is managed */
#define NC_DEFINE_OPT_RC_DECL(NAME) \
    static inline NAME NAME##_inc(NAME o); \
    static inline void NAME##_dec(NAME o);

#define NC_DEFINE_OPT_RC(NAME, T_INC, T_DEC) \
    static inline NAME NAME##_inc(NAME o) { \
        if (o.is_some) { T_INC(o.value); } \
        return o; \
    } \
    static inline void NAME##_dec(NAME o) { \
        if (o.is_some) { T_DEC(o.value); } \
    }

/* Result value template: res[T, E] */
#define NC_DEFINE_RES(NAME, T, E) \
    typedef struct { \
        bool is_ok; \
        union { \
            T ok; \
            E err; \
        } data; \
    } NAME; \
    static inline NAME NAME##_ok(T v) { \
        NAME r; r.is_ok = true; r.data.ok = v; return r; \
    } \
    static inline NAME NAME##_err(E e) { \
        NAME r; r.is_ok = false; r.data.err = e; return r; \
    }

/* Opt-in Perceus-RC value-struct helpers for res[T, E] when T and/or E is managed */
#define NC_DEFINE_RES_RC_DECL(NAME) \
    static inline NAME NAME##_inc(NAME r); \
    static inline void NAME##_dec(NAME r);

#define NC_DEFINE_RES_RC(NAME, T_INC, T_DEC, E_INC, E_DEC) \
    static inline NAME NAME##_inc(NAME r) { \
        if (r.is_ok) { T_INC(r.data.ok); } else { E_INC(r.data.err); } \
        return r; \
    } \
    static inline void NAME##_dec(NAME r) { \
        if (r.is_ok) { T_DEC(r.data.ok); } else { E_DEC(r.data.err); } \
    }

/* Perceus-RC Vec template: vec[T] with unique in-place reuse & COW on shared rc > 1 */
#define NC_NOOP_RC(x) ((void)(x))
#define NC_VEC_NEW_INC(NAME) \
    static inline NAME NAME##_new(void) { \
        NAME b = (NAME)malloc(sizeof(NAME##_buf)); \
        if (!b) nc_oom(); \
        b->hdr.rc = 1; \
        b->len = 0; \
        b->cap = 0; \
        b->data = NULL; \
        NC_COUNT_LIVE(1); \
        return b; \
    } \
    static inline NAME NAME##_inc(NAME v) { \
        if (v) (void)nc_rc_add(&v->hdr.rc, 1); \
        return v; \
    }

#define NC_VEC_OPS(NAME, ELEM_T, OPT_T, ELEM_INC, ELEM_DEC) \
    static NC_COLD NAME NAME##_clone_slow(NAME v) { \
        NAME copy = NAME##_new(); \
        if (v->len > 0) { \
            copy->cap = v->len; \
            copy->len = v->len; \
            copy->data = (ELEM_T*)malloc((size_t)copy->cap * sizeof(ELEM_T)); \
            if (!copy->data) nc_oom(); \
            memcpy(copy->data, v->data, (size_t)v->len * sizeof(ELEM_T)); \
            for (int64_t i = 0; i < copy->len; i++) { ELEM_INC(copy->data[i]); } \
        } \
        NAME##_dec(v); \
        return copy; \
    } \
    static inline NAME NAME##_ensure_unique(NAME v) { \
        if (NC_UNLIKELY(!nc_rc_is_unique(&v->hdr.rc))) return NAME##_clone_slow(v); \
        NC_COUNT_REUSE(); \
        return v; \
    } \
    static inline NAME NAME##_push(NAME v, ELEM_T elem) { \
        /* Retained first: if elem reaches v, v is then shared and gets copied. */ \
        ELEM_INC(elem); \
        v = NAME##_ensure_unique(v); \
        if (v->len >= v->cap) { \
            int64_t ncap = v->cap == 0 ? 4 : v->cap * 2; \
            ELEM_T* ndata = (ELEM_T*)realloc(v->data, (size_t)ncap * sizeof(ELEM_T)); \
            if (!ndata) nc_oom(); \
            v->data = ndata; \
            v->cap = ncap; \
        } \
        v->data[v->len++] = elem; \
        return v; \
    } \
    static inline OPT_T NAME##_pop(NAME* restrict vp) { \
        NAME v = *vp; \
        if (NC_UNLIKELY(!v || v->len == 0)) return OPT_T##_none(); \
        v = NAME##_ensure_unique(v); \
        *vp = v; \
        ELEM_T out = v->data[--v->len]; \
        return OPT_T##_some(out); \
    } \
    static inline int64_t NAME##_len(NAME v) { \
        return v ? v->len : 0; \
    } \
    static inline OPT_T NAME##_get(NAME v, int64_t idx) { \
        if (NC_UNLIKELY(!v || (uint64_t)idx >= (uint64_t)v->len)) return OPT_T##_none(); \
        return OPT_T##_some(v->data[idx]); \
    } \
    static inline ELEM_T NAME##_at(NAME v, int64_t idx) { \
        if (NC_UNLIKELY(!v || (uint64_t)idx >= (uint64_t)v->len)) nc_bounds_fail(idx, v ? v->len : 0); \
        return v->data[idx]; \
    } \
    static inline ELEM_T NAME##_at_unchecked(NAME v, int64_t idx) { \
        return v->data[idx]; \
    } \
    /* Pointer to a writable element. Copies the buffer first if it is shared. */ \
    static inline ELEM_T* NAME##_slot(NAME* restrict vp, int64_t idx) { \
        NAME v = *vp; \
        if (NC_UNLIKELY(!v || (uint64_t)idx >= (uint64_t)v->len)) nc_bounds_fail(idx, v ? v->len : 0); \
        if (NC_UNLIKELY(!nc_rc_is_unique(&v->hdr.rc))) { v = NAME##_clone_slow(v); *vp = v; } \
        return &v->data[idx]; \
    } \
    static inline void NAME##_swap(NAME* restrict vp, int64_t i, int64_t j) { \
        ELEM_T* a = NAME##_slot(vp, i); \
        ELEM_T* b = NAME##_slot(vp, j); \
        ELEM_T tmp = *a; \
        *a = *b; \
        *b = tmp; \
    } \
    static inline void NAME##_insert(NAME* restrict vp, int64_t idx, ELEM_T elem) { \
        NAME v = *vp; \
        if (NC_UNLIKELY(!v || (uint64_t)idx > (uint64_t)v->len)) nc_bounds_fail(idx, v ? v->len : 0); \
        ELEM_INC(elem); \
        v = NAME##_ensure_unique(v); \
        *vp = v; \
        if (NC_UNLIKELY(v->len >= v->cap)) { \
            int64_t ncap = v->cap == 0 ? 4 : v->cap * 2; \
            ELEM_T* ndata = (ELEM_T*)realloc(v->data, (size_t)ncap * sizeof(ELEM_T)); \
            if (!ndata) nc_oom(); \
            v->data = ndata; \
            v->cap = ncap; \
        } \
        memmove(v->data + idx + 1, v->data + idx, (size_t)(v->len - idx) * sizeof(ELEM_T)); \
        v->data[idx] = elem; \
        v->len++; \
    } \
    /* The caller takes over the vector's reference to the removed element. */ \
    static inline ELEM_T NAME##_remove(NAME* restrict vp, int64_t idx) { \
        NAME v = *vp; \
        if (NC_UNLIKELY(!v || (uint64_t)idx >= (uint64_t)v->len)) nc_bounds_fail(idx, v ? v->len : 0); \
        v = NAME##_ensure_unique(v); \
        *vp = v; \
        ELEM_T out = v->data[idx]; \
        memmove(v->data + idx, v->data + idx + 1, (size_t)(v->len - idx - 1) * sizeof(ELEM_T)); \
        v->len--; \
        return out; \
    } \
    static inline NAME NAME##_slice(NAME v, int64_t start, int64_t end) { \
        int64_t len = v ? v->len : 0; \
        if (end < 0 || end > len) nc_bounds_fail(end, len); \
        if (start < 0 || start > end) nc_bounds_fail(start, end); \
        NAME out = NAME##_new(); \
        if (end > start) { \
            int64_t n = end - start; \
            out->data = (ELEM_T*)malloc((size_t)n * sizeof(ELEM_T)); \
            if (!out->data) nc_oom(); \
            memcpy(out->data, v->data + start, (size_t)n * sizeof(ELEM_T)); \
            out->len = n; \
            out->cap = n; \
            for (int64_t i = 0; i < n; i++) { ELEM_INC(out->data[i]); } \
        } \
        return out; \
    }

#define NC_DEFINE_VEC(NAME, ELEM_T, OPT_T, ELEM_INC, ELEM_DEC) \
    typedef struct { \
        nc_rc_hdr hdr; \
        int64_t len; \
        int64_t cap; \
        ELEM_T* data; \
    } NAME##_buf; \
    typedef NAME##_buf* NAME; \
    NC_VEC_NEW_INC(NAME) \
    static inline void NAME##_dec(NAME v) { \
        if (!v) return; \
        if (nc_rc_add(&v->hdr.rc, -1) == 0) { \
            for (int64_t i = 0; i < v->len; i++) { ELEM_DEC(v->data[i]); } \
            free(v->data); \
            free(v); \
            NC_COUNT_LIVE(-1); \
        } \
    } \
    NC_VEC_OPS(NAME, ELEM_T, OPT_T, ELEM_INC, ELEM_DEC)

/* vec[...] of a recursive type: the handle is declared before the types that
   hold it, and release goes through a work list so depth uses no C stack. */
#define NC_DECLARE_VEC_HANDLE(NAME) \
    typedef struct NAME##_buf NAME##_buf; \
    typedef NAME##_buf* NAME; \
    static inline NAME NAME##_inc(NAME h); \
    static inline void NAME##_release(NAME h, nc_drop_node** list); \
    static inline void NAME##_dec(NAME h);

#define NC_DEFINE_VEC_REC(NAME, ELEM_T, OPT_T, ELEM_INC, ELEM_RELEASE) \
    struct NAME##_buf { \
        nc_drop_node drop; \
        nc_rc_hdr hdr; \
        int64_t len; \
        int64_t cap; \
        ELEM_T* data; \
    }; \
    NC_VEC_NEW_INC(NAME) \
    static inline void NAME##_destroy(nc_drop_node* node, nc_drop_node** list) { \
        NAME v = (NAME)(void*)node; \
        for (int64_t i = 0; i < v->len; i++) { ELEM_RELEASE(v->data[i], list); } \
        free(v->data); \
        free(v); \
        NC_COUNT_LIVE(-1); \
    } \
    static inline void NAME##_release(NAME v, nc_drop_node** list) { \
        if (!v || nc_rc_add(&v->hdr.rc, -1) != 0) return; \
        v->drop.destroy = NAME##_destroy; \
        v->drop.next = *list; \
        *list = &v->drop; \
    } \
    static inline void NAME##_dec(NAME v) { \
        nc_drop_node* list = NULL; \
        NAME##_release(v, &list); \
        nc_drop_drain(&list); \
    } \
    NC_VEC_OPS(NAME, ELEM_T, OPT_T, ELEM_INC, ELEM_RELEASE)

/* Ascending order for vec.sort(). NaN sorts after every other float; str compares bytes. */
#define NC_LESS_INT(a, b) ((a) < (b))
#define NC_LESS_FLOAT(a, b) ((a) < (b) || ((b) != (b) && (a) == (a)))
#define NC_LESS_STR(a, b) (strcmp((a) ? (a) : "", (b) ? (b) : "") < 0)

/* Stable merge sort: insertion-sorted runs of 16, then bottom-up merges. O(n log n) worst case.
   Elements only move, so reference counts do not change. */
#define NC_DEFINE_VEC_SORT(NAME, ELEM_T, LESS) \
    static inline void NAME##_sort(NAME* vp) { \
        const int64_t run = 16; \
        if (!*vp || (*vp)->len < 2) return; \
        NAME v = NAME##_ensure_unique(*vp); \
        *vp = v; \
        int64_t n = v->len; \
        ELEM_T* a = v->data; \
        for (int64_t lo = 0; lo < n; lo += run) { \
            int64_t hi = n - lo < run ? n : lo + run; \
            for (int64_t i = lo + 1; i < hi; i++) { \
                ELEM_T x = a[i]; \
                int64_t j = i; \
                while (j > lo && LESS(x, a[j - 1])) { a[j] = a[j - 1]; j--; } \
                a[j] = x; \
            } \
        } \
        if (n <= run) return; \
        ELEM_T* buf = (ELEM_T*)malloc((size_t)n * sizeof(ELEM_T)); \
        if (!buf) nc_oom(); \
        ELEM_T* src = a; \
        ELEM_T* dst = buf; \
        for (int64_t w = run; w < n; w *= 2) { \
            for (int64_t lo = 0; lo < n; lo += 2 * w) { \
                int64_t mid = n - lo < w ? n : lo + w; \
                int64_t hi = n - lo < 2 * w ? n : lo + 2 * w; \
                int64_t i = lo, j = mid, k = lo; \
                while (i < mid && j < hi) { \
                    if (LESS(src[j], src[i])) { dst[k++] = src[j++]; } else { dst[k++] = src[i++]; } \
                } \
                while (i < mid) dst[k++] = src[i++]; \
                while (j < hi) dst[k++] = src[j++]; \
            } \
            ELEM_T* t = src; src = dst; dst = t; \
        } \
        if (src != a) memcpy(a, src, (size_t)n * sizeof(ELEM_T)); \
        free(buf); \
    }

/* sort_by: the same merge sort with a caller's comparator. It runs on a copy of the
   element handles, so the vector stays readable and unchanged while the comparator
   runs, and every step yields a permutation however inconsistent the answers are. */
#define NC_DEFINE_VEC_SORT_BY(NAME, ELEM_T) \
    static inline void NAME##_sort_by(NAME* vp, void* env, bool (*less)(void*, ELEM_T, ELEM_T)) { \
        const int64_t run = 16; \
        if (!*vp || (*vp)->len < 2) return; \
        NAME v = NAME##_ensure_unique(*vp); \
        *vp = v; \
        int64_t n = v->len; \
        ELEM_T* a = (ELEM_T*)malloc((size_t)n * sizeof(ELEM_T)); \
        ELEM_T* buf = (ELEM_T*)malloc((size_t)n * sizeof(ELEM_T)); \
        if (!a || !buf) nc_oom(); \
        memcpy(a, v->data, (size_t)n * sizeof(ELEM_T)); \
        for (int64_t lo = 0; lo < n; lo += run) { \
            int64_t hi = n - lo < run ? n : lo + run; \
            for (int64_t i = lo + 1; i < hi; i++) { \
                ELEM_T x = a[i]; \
                int64_t j = i; \
                while (j > lo && less(env, x, a[j - 1])) { a[j] = a[j - 1]; j--; } \
                a[j] = x; \
            } \
        } \
        ELEM_T* src = a; \
        ELEM_T* dst = buf; \
        for (int64_t w = run; w < n; w *= 2) { \
            for (int64_t lo = 0; lo < n; lo += 2 * w) { \
                int64_t mid = n - lo < w ? n : lo + w; \
                int64_t hi = n - lo < 2 * w ? n : lo + 2 * w; \
                int64_t i = lo, j = mid, k = lo; \
                while (i < mid && j < hi) { \
                    if (less(env, src[j], src[i])) { dst[k++] = src[j++]; } else { dst[k++] = src[i++]; } \
                } \
                while (i < mid) dst[k++] = src[i++]; \
                while (j < hi) dst[k++] = src[j++]; \
            } \
            ELEM_T* t = src; src = dst; dst = t; \
        } \
        memcpy(v->data, src, (size_t)n * sizeof(ELEM_T)); \
        free(a); \
        free(buf); \
    }

/* Structured Concurrency Scope (Cross-platform: Win32 threads / POSIX pthreads) */
#if !defined(NC_RT_USE_OBJ) || defined(NC_NEEDS_OS_HEADERS)
#ifdef _WIN32
typedef struct {
    void* (*fn)(void*);
    void* arg;
} nc_win_thread_arg;

static unsigned __stdcall nc_win_thread_trampoline(void* p) {
    nc_win_thread_arg* ta = (nc_win_thread_arg*)p;
    void* (*fn)(void*) = ta->fn;
    void* arg = ta->arg;
    free(ta);
    fn(arg);
    return 0;
}

typedef struct {
    HANDLE* threads;
    int64_t len;
    int64_t cap;
} nc_scope;

static inline nc_scope nc_scope_new(void) {
    nc_scope s;
    s.threads = NULL;
    s.len = 0;
    s.cap = 0;
    return s;
}

static inline void nc_scope_spawn(nc_scope* s, void* (*fn)(void*), void* arg) {
    if (s->len >= s->cap) {
        int64_t ncap = s->cap == 0 ? 4 : s->cap * 2;
        HANDLE* nt = (HANDLE*)realloc(s->threads, (size_t)ncap * sizeof(HANDLE));
        if (!nt) nc_oom();
        s->threads = nt;
        s->cap = ncap;
    }
    nc_win_thread_arg* ta = (nc_win_thread_arg*)malloc(sizeof(nc_win_thread_arg));
    if (!ta) nc_oom();
    ta->fn = fn;
    ta->arg = arg;
    if (!nc_str_rc_mt) { nc_str_cc_flush(); nc_str_rc_mt = 1; }
    uintptr_t h = _beginthreadex(NULL, 0, nc_win_thread_trampoline, ta, 0, NULL);
    if (h == 0) {
        free(ta);
        fprintf(stderr, "NC CONCURRENCY FAILURE: _beginthreadex failed\n");
        exit(104);
    }
    s->threads[s->len++] = (HANDLE)h;
}

static inline void nc_scope_join(nc_scope* s) {
    for (int64_t i = 0; i < s->len; i++) {
        WaitForSingleObject(s->threads[i], INFINITE);
        CloseHandle(s->threads[i]);
    }
    free(s->threads);
    s->threads = NULL;
    s->len = 0;
    s->cap = 0;
}
#else
typedef struct {
    pthread_t* threads;
    int64_t len;
    int64_t cap;
} nc_scope;

static inline nc_scope nc_scope_new(void) {
    nc_scope s;
    s.threads = NULL;
    s.len = 0;
    s.cap = 0;
    return s;
}

static inline void nc_scope_spawn(nc_scope* s, void* (*fn)(void*), void* arg) {
    if (s->len >= s->cap) {
        int64_t ncap = s->cap == 0 ? 4 : s->cap * 2;
        pthread_t* nt = (pthread_t*)realloc(s->threads, (size_t)ncap * sizeof(pthread_t));
        if (!nt) nc_oom();
        s->threads = nt;
        s->cap = ncap;
    }
    if (!nc_str_rc_mt) { nc_str_cc_flush(); nc_str_rc_mt = 1; }
    if (pthread_create(&s->threads[s->len], NULL, fn, arg) != 0) {
        fprintf(stderr, "NC CONCURRENCY FAILURE: pthread_create failed\n");
        exit(104);
    }
    s->len++;
}

static inline void nc_scope_join(nc_scope* s) {
    for (int64_t i = 0; i < s->len; i++) {
        pthread_join(s->threads[i], NULL);
    }
    free(s->threads);
    s->threads = NULL;
    s->len = 0;
    s->cap = 0;
}
#endif
#endif

/* Monotonic timer helpers (Phase D #11 Step 1): unaffected by NTP wall-clock jumps. */
#ifndef NC_RT_USE_OBJ
NC_RT_API int64_t nc_mono_ms(void) {
#ifdef _WIN32
    return (int64_t)GetTickCount64();
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
    }
    return 0;
#endif
}
#else
NC_RT_API int64_t nc_mono_ms(void);
#endif

static inline int nc_deadline_expired(int64_t deadline_ms) {
    if (deadline_ms <= 0) return 0;
    return nc_mono_ms() >= deadline_ms;
}

/* Cooperative cancellation token (Phase D #11 Step 1B): strict C99, lock-free, cross-OS. */
typedef struct {
#if defined(_WIN32)
    volatile LONG cancelled;
#else
    volatile int cancelled;
#endif
    int64_t deadline_ms; /* 0 = no deadline; >0 = monotonic ms deadline */
} nc_cancel_token;

static inline void nc_cancel_init(nc_cancel_token* tok) {
    if (!tok) return;
    tok->deadline_ms = 0;
#if defined(_WIN32)
    InterlockedExchange(&tok->cancelled, 0);
#elif defined(__GNUC__) || defined(__clang__)
    __atomic_store_n(&tok->cancelled, 0, __ATOMIC_RELEASE);
#else
    tok->cancelled = 0;
#endif
}

static inline void nc_cancel_init_deadline(nc_cancel_token* tok, int64_t timeout_ms) {
    if (!tok) return;
    nc_cancel_init(tok);
    if (timeout_ms > 0) {
        int64_t now = nc_mono_ms();
        tok->deadline_ms = (timeout_ms > INT64_MAX - now) ? INT64_MAX : (now + timeout_ms);
    }
}

static inline void nc_cancel_trigger(nc_cancel_token* tok) {
    if (!tok) return;
#if defined(_WIN32)
    InterlockedExchange(&tok->cancelled, 1);
#elif defined(__GNUC__) || defined(__clang__)
    __atomic_store_n(&tok->cancelled, 1, __ATOMIC_RELEASE);
#else
    tok->cancelled = 1;
#endif
}

static inline int nc_cancel_is_cancelled(const nc_cancel_token* tok) {
    int flag;
    if (!tok) return 0;
#if defined(_WIN32)
    flag = (InterlockedCompareExchange((volatile LONG*)(uintptr_t)&tok->cancelled, 0, 0) != 0);
#elif defined(__GNUC__) || defined(__clang__)
    flag = (__atomic_load_n(&tok->cancelled, __ATOMIC_ACQUIRE) != 0);
#else
    flag = (tok->cancelled != 0);
#endif
    if (flag) return 1;
    return nc_deadline_expired(tok->deadline_ms);
}

/* Raw stdlib helpers used by capability-gated builtins (fs_read, fs_write, env_get) */

/* Scoped runtime capability guards (compiled from nc.toml [policy].allow_hosts / allow_paths) */
static inline bool nc_policy_host_allowed(const char* host) {
#ifdef NC_POLICY_ALLOW_HOSTS
    const char* list = NC_POLICY_ALLOW_HOSTS;
    if (!list || list[0] == '\0') return true;
    if (!host) return false;
    const char* p = list;
    while (*p) {
        const char* comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        if (strlen(host) == len && strncmp(host, p, len) == 0) return true;
        if (!comma) break;
        p = comma + 1;
    }
    return false;
#else
    (void)host;
    return true;
#endif
}

static inline bool nc_path_prefix_eq(const char* path, const char* prefix, size_t len) {
    for (size_t i = 0; i < len; i++) {
        char a = path[i] == '\\' ? '/' : path[i];
        char b = prefix[i] == '\\' ? '/' : prefix[i];
        if (a == '\0' || a != b) return false;
    }
    if (len > 0) {
        char last_p = prefix[len - 1] == '\\' ? '/' : prefix[len - 1];
        if (last_p != '/') {
            char next = path[len];
            if (next != '\0' && next != '/' && next != '\\') return false;
        }
    }
    return true;
}

static inline bool nc_path_has_parent_segment(const char* path) {
    const char* s = path;
    while (*s) {
        bool at_seg_start = (s == path || s[-1] == '/' || s[-1] == '\\');
        if (at_seg_start && s[0] == '.' && s[1] == '.' &&
            (s[2] == '\0' || s[2] == '/' || s[2] == '\\')) {
            return true;
        }
        s++;
    }
    return false;
}

static inline bool nc_policy_path_allowed(const char* path) {
#ifdef NC_POLICY_ALLOW_PATHS
    const char* list = NC_POLICY_ALLOW_PATHS;
    if (!list || list[0] == '\0') return true;
    if (!path) return false;
    if (nc_path_has_parent_segment(path)) return false;
    const char* p = list;
    while (*p) {
        const char* comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        if (len > 0 && nc_path_prefix_eq(path, p, len)) return true;
        if (!comma) break;
        p = comma + 1;
    }
    return false;
#else
    (void)path;
    return true;
#endif
}

/* Thread-local in-memory filesystem handler for `provide { MemFs } { ... }` tests. */
#if defined(_MSC_VER)
#define NC_MEMFS_TLS __declspec(thread)
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define NC_MEMFS_TLS _Thread_local
#else
#define NC_MEMFS_TLS __thread
#endif

typedef struct {
    char* path;
    char* data;
    size_t len;
} nc_memfs_entry_t;

static NC_MEMFS_TLS int nc_memfs_active = 0;
static NC_MEMFS_TLS nc_memfs_entry_t* nc_memfs_entries = NULL;
static NC_MEMFS_TLS size_t nc_memfs_count = 0;
static NC_MEMFS_TLS size_t nc_memfs_cap = 0;

static inline void nc_memfs_reset(void) {
    for (size_t i = 0; i < nc_memfs_count; i++) {
        free(nc_memfs_entries[i].path);
        free(nc_memfs_entries[i].data);
    }
    free(nc_memfs_entries);
    nc_memfs_entries = NULL;
    nc_memfs_count = 0;
    nc_memfs_cap = 0;
}

static inline void nc_memfs_enable(void) {
    nc_memfs_active++;
}

static inline void nc_memfs_disable(void) {
    if (nc_memfs_active > 0) {
        nc_memfs_active--;
        if (nc_memfs_active == 0) {
            nc_memfs_reset();
        }
    }
}

static inline int64_t nc_memfs_write(const char* path, const char* content) {
    if (!path) return -1;
    const char* data = content ? content : "";
    size_t dlen = strlen(data);
    char* copy = (char*)malloc(dlen + 1);
    if (!copy) nc_oom();
    memcpy(copy, data, dlen);
    copy[dlen] = '\0';
    for (size_t i = 0; i < nc_memfs_count; i++) {
        if (strcmp(nc_memfs_entries[i].path, path) == 0) {
            free(nc_memfs_entries[i].data);
            nc_memfs_entries[i].data = copy;
            nc_memfs_entries[i].len = dlen;
            return (int64_t)dlen;
        }
    }
    if (nc_memfs_count == nc_memfs_cap) {
        size_t new_cap = nc_memfs_cap == 0 ? 8 : nc_memfs_cap * 2;
        nc_memfs_entry_t* grown = (nc_memfs_entry_t*)realloc(nc_memfs_entries, new_cap * sizeof(nc_memfs_entry_t));
        if (!grown) { free(copy); nc_oom(); }
        nc_memfs_entries = grown;
        nc_memfs_cap = new_cap;
    }
    size_t plen = strlen(path);
    char* pcopy = (char*)malloc(plen + 1);
    if (!pcopy) { free(copy); nc_oom(); }
    memcpy(pcopy, path, plen);
    pcopy[plen] = '\0';
    nc_memfs_entries[nc_memfs_count].path = pcopy;
    nc_memfs_entries[nc_memfs_count].data = copy;
    nc_memfs_entries[nc_memfs_count].len = dlen;
    nc_memfs_count++;
    return (int64_t)dlen;
}

static inline char* nc_memfs_read(const char* path) {
    if (!path) return NULL;
    for (size_t i = 0; i < nc_memfs_count; i++) {
        if (strcmp(nc_memfs_entries[i].path, path) == 0) {
            size_t len = nc_memfs_entries[i].len;
            char* out = (char*)malloc(len + 1);
            if (!out) nc_oom();
            memcpy(out, nc_memfs_entries[i].data, len);
            out[len] = '\0';
            return nc_str_own(out);
        }
    }
    return NULL;
}

static inline bool nc_memfs_exists(const char* path) {
    if (!path) return false;
    for (size_t i = 0; i < nc_memfs_count; i++) {
        if (strcmp(nc_memfs_entries[i].path, path) == 0) return true;
    }
    return false;
}

static inline char* nc_raw_fs_read(nc_str path) {
    if (nc_memfs_active > 0) return nc_memfs_read(path);
    if (!nc_policy_path_allowed(path)) return NULL;
    FILE* fp = fopen(path ? path : "", "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long sz = ftell(fp);
    if (sz < 0) { fclose(fp); return NULL; }
    rewind(fp);
    char* buf = (char*)malloc((size_t)sz + 1);
    if (!buf) { fclose(fp); nc_oom(); }
    size_t n = fread(buf, 1, (size_t)sz, fp);
    buf[n] = '\0';
    fclose(fp);
    return nc_str_own(buf);
}

static inline int64_t nc_raw_fs_write(nc_str path, nc_str content) {
    if (nc_memfs_active > 0) return nc_memfs_write(path, content);
    if (!nc_policy_path_allowed(path)) return -1;
    FILE* fp = fopen(path ? path : "", "wb");
    if (!fp) return -1;
    size_t len = content ? strlen(content) : 0;
    size_t written = fwrite(content ? content : "", 1, len, fp);
    fclose(fp);
    if (written != len) return -1;
    return (int64_t)written;
}

static inline bool nc_policy_env_allowed(const char* key) {
#ifdef NC_POLICY_ALLOW_ENV
    const char* list = NC_POLICY_ALLOW_ENV;
    if (!list || list[0] == '\0') return true;
    if (!key) return false;
    const char* p = list;
    while (*p) {
        const char* comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        if (strlen(key) == len && strncmp(key, p, len) == 0) return true;
        if (!comma) break;
        p = comma + 1;
    }
    return false;
#else
    (void)key;
    return true;
#endif
}

static inline bool nc_policy_cmd_allowed(const char* cmd) {
#ifdef NC_POLICY_ALLOW_CMDS
    const char* list = NC_POLICY_ALLOW_CMDS;
    if (!list || list[0] == '\0') return true;
    if (!cmd || cmd[0] == '\0') return false;
    for (const char* c = cmd; *c; c++) {
        if (*c == ';' || *c == '|' || *c == '&' || *c == '`' || *c == '$' || *c == '\n' || *c == '\r') {
            return false;
        }
    }
    const char* p = list;
    while (*p) {
        const char* comma = strchr(p, ',');
        size_t len = comma ? (size_t)(comma - p) : strlen(p);
        if (len > 0 && strncmp(cmd, p, len) == 0 && (cmd[len] == '\0' || cmd[len] == ' ' || cmd[len] == '\t')) {
            return true;
        }
        if (!comma) break;
        p = comma + 1;
    }
    return false;
#else
    (void)cmd;
    return true;
#endif
}

static inline bool nc_fs_exists(nc_str path) {
    if (nc_memfs_active > 0) return nc_memfs_exists(path);
    if (!path || !nc_policy_path_allowed(path)) return false;
    FILE* fp = fopen(path, "rb");
    if (!fp) return false;
    fclose(fp);
    return true;
}

static inline int64_t nc_raw_fs_remove(nc_str path) {
    if (!path || !nc_policy_path_allowed(path)) return -1;
    return remove(path) == 0 ? 0 : -1;
}

/* Remove an empty directory only. Opening a directory with fopen fails on Windows. */
static inline bool nc_fs_rmdir(nc_str path) {
    if (!path || !*path || !nc_policy_path_allowed(path) || nc_memfs_active) return false;
#ifdef _WIN32
    if (RemoveDirectoryA(path)) return true;
    DWORD err = GetLastError();
    return err == ERROR_PATH_NOT_FOUND || err == ERROR_FILE_NOT_FOUND;
#else
    return rmdir(path) == 0 || errno == ENOENT;
#endif
}

static inline int64_t nc_raw_fs_mkdir(nc_str path) {
    if (!path || path[0] == '\0' || !nc_policy_path_allowed(path)) return -1;
#ifdef _WIN32
    if (CreateDirectoryA(path, NULL)) return 0;
    return GetLastError() == ERROR_ALREADY_EXISTS ? 0 : -1;
#else
    return (mkdir(path, 0777) == 0 || errno == EEXIST) ? 0 : -1;
#endif
}

#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#endif
/* Crash-safe durability primitives for append-only WAL/KV stores (Sila) */
static inline int64_t nc_raw_fs_rename(nc_str src, nc_str dst) {
    if (!src || !dst) return -1;
    if (!nc_policy_path_allowed(src) || !nc_policy_path_allowed(dst)) return -1;
#ifdef _WIN32
    return MoveFileExA(src, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1;
#else
    return rename(src, dst) == 0 ? 0 : -1;
#endif
}

static inline int64_t nc_raw_fs_sync(nc_str path) {
    if (!path || !nc_policy_path_allowed(path)) return -1;
#ifdef _WIN32
    HANDLE h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    BOOL ok = FlushFileBuffers(h);
    CloseHandle(h);
    return ok ? 0 : -1;
#else
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
#ifdef __APPLE__
    int rc = fcntl(fd, F_FULLFSYNC);
    if (rc != 0) rc = fsync(fd);
#else
    int rc = fsync(fd);
#endif
    close(fd);
    return rc == 0 ? 0 : -1;
#endif
}

static inline int64_t nc_raw_fs_append(nc_str path, nc_str content) {
    if (!path || !nc_policy_path_allowed(path)) return -1;
    const char* data = content ? content : "";
    size_t len = strlen(data);
#ifdef _WIN32
    HANDLE h = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ,
                           NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    DWORD written = 0;
    BOOL ok = len == 0 ? TRUE : WriteFile(h, data, (DWORD)len, &written, NULL);
    if (ok) ok = FlushFileBuffers(h);
    CloseHandle(h);
    return (ok && (size_t)written == len) ? (int64_t)written : -1;
#else
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (fd < 0) return -1;
    size_t off = 0;
    while (off < len) {
        ssize_t n = write(fd, data + off, len - off);
        if (n <= 0) { close(fd); return -1; }
        off += (size_t)n;
    }
#ifdef __APPLE__
    int rc = fcntl(fd, F_FULLFSYNC);
    if (rc != 0) rc = fsync(fd);
#else
    int rc = fsync(fd);
#endif
    close(fd);
    return rc == 0 ? (int64_t)off : -1;
#endif
}

static inline int64_t nc_raw_fs_write_atomic(nc_str path, nc_str content) {
    if (!path || !nc_policy_path_allowed(path)) return -1;
    size_t plen = strlen(path);
    char* tmp = (char*)malloc(plen + 32);
    if (!tmp) return -1;
#ifdef _WIN32
    snprintf(tmp, plen + 32, "%s.tmp.%lu", path, (unsigned long)GetCurrentProcessId());
    if (!nc_policy_path_allowed(tmp)) { free(tmp); return -1; }
    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { free(tmp); return -1; }
    const char* data = content ? content : "";
    size_t len = strlen(data);
    DWORD written = 0;
    BOOL ok = len == 0 ? TRUE : WriteFile(h, data, (DWORD)len, &written, NULL);
    if (ok) ok = FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok || (size_t)written != len) {
        DeleteFileA(tmp);
        free(tmp);
        return -1;
    }
    int64_t rc = nc_raw_fs_rename(tmp, path);
    if (rc != 0) DeleteFileA(tmp);
    free(tmp);
    return rc == 0 ? (int64_t)len : -1;
#else
    snprintf(tmp, plen + 32, "%s.tmp.%ld", path, (long)getpid());
    if (!nc_policy_path_allowed(tmp)) { free(tmp); return -1; }
    int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (fd < 0) { free(tmp); return -1; }
    const char* data = content ? content : "";
    size_t len = strlen(data);
    size_t off = 0;
    while (off < len) {
        ssize_t n = write(fd, data + off, len - off);
        if (n <= 0) { close(fd); unlink(tmp); free(tmp); return -1; }
        off += (size_t)n;
    }
#ifdef __APPLE__
    int sr = fcntl(fd, F_FULLFSYNC);
    if (sr != 0) sr = fsync(fd);
#else
    int sr = fsync(fd);
#endif
    close(fd);
    if (sr != 0) { unlink(tmp); free(tmp); return -1; }
    int64_t rc = nc_raw_fs_rename(tmp, path);
    if (rc != 0) unlink(tmp);
    free(tmp);
    return rc == 0 ? (int64_t)len : -1;
#endif
}

typedef struct {
    char* key;
    char* val;
} nc_memenv_entry_t;

static NC_PROVIDE_TLS int nc_memenv_active = 0;
static NC_PROVIDE_TLS nc_memenv_entry_t* nc_memenv_entries = NULL;
static NC_PROVIDE_TLS size_t nc_memenv_count = 0;
static NC_PROVIDE_TLS size_t nc_memenv_cap = 0;

static inline void nc_memenv_reset(void) {
    for (size_t i = 0; i < nc_memenv_count; i++) {
        free(nc_memenv_entries[i].key);
        free(nc_memenv_entries[i].val);
    }
    free(nc_memenv_entries);
    nc_memenv_entries = NULL;
    nc_memenv_count = 0;
    nc_memenv_cap = 0;
}

static inline void nc_memenv_enable(void) { nc_memenv_active++; }
static inline void nc_memenv_disable(void) {
    if (nc_memenv_active > 0) {
        nc_memenv_active--;
        if (nc_memenv_active == 0) {
            nc_memenv_reset();
        }
    }
}

static inline void nc_memenv_set(const char* key, const char* val) {
    if (!key) return;
    const char* v = val ? val : "";
    size_t vlen = strlen(v);
    char* vcopy = (char*)malloc(vlen + 1);
    if (!vcopy) nc_oom();
    memcpy(vcopy, v, vlen + 1);
    for (size_t i = 0; i < nc_memenv_count; i++) {
        if (strcmp(nc_memenv_entries[i].key, key) == 0) {
            free(nc_memenv_entries[i].val);
            nc_memenv_entries[i].val = vcopy;
            return;
        }
    }
    if (nc_memenv_count == nc_memenv_cap) {
        size_t new_cap = nc_memenv_cap == 0 ? 8 : nc_memenv_cap * 2;
        nc_memenv_entry_t* grown = (nc_memenv_entry_t*)realloc(
            nc_memenv_entries, new_cap * sizeof(nc_memenv_entry_t));
        if (!grown) { free(vcopy); nc_oom(); }
        nc_memenv_entries = grown;
        nc_memenv_cap = new_cap;
    }
    size_t klen = strlen(key);
    char* kcopy = (char*)malloc(klen + 1);
    if (!kcopy) { free(vcopy); nc_oom(); }
    memcpy(kcopy, key, klen + 1);
    nc_memenv_entries[nc_memenv_count].key = kcopy;
    nc_memenv_entries[nc_memenv_count].val = vcopy;
    nc_memenv_count++;
}

static inline nc_str nc_raw_env_get(nc_str key) {
    if (nc_memenv_active > 0) {
        if (!key) return NULL;
        for (size_t i = 0; i < nc_memenv_count; i++) {
            if (strcmp(nc_memenv_entries[i].key, key) == 0) {
                return nc_memenv_entries[i].val;
            }
        }
        return NULL;
    }
    if (!key || !nc_policy_env_allowed(key)) return NULL;
    return getenv(key);
}

/* Proc stdlib helpers (requires uses [Proc], cross-platform POSIX + Win32) */
static inline char* nc_raw_proc_run(nc_str cmd) {
    if (!cmd || !nc_policy_cmd_allowed(cmd)) return NULL;
#ifdef _WIN32
    FILE* fp = _popen(cmd, "rb");
#else
    FILE* fp = popen(cmd, "r");
#endif
    if (!fp) return NULL;
    size_t cap = 256;
    size_t len = 0;
    char* buf = (char*)malloc(cap);
    if (!buf) {
#ifdef _WIN32
        _pclose(fp);
#else
        pclose(fp);
#endif
        nc_oom();
    }
    for (;;) {
        if (len + 128 >= cap) {
            cap *= 2;
            char* nb = (char*)realloc(buf, cap);
            if (!nb) {
                free(buf);
#ifdef _WIN32
                _pclose(fp);
#else
                pclose(fp);
#endif
                nc_oom();
            }
            buf = nb;
        }
        size_t n = fread(buf + len, 1, cap - len - 1, fp);
        len += n;
        if (n == 0) break;
    }
    buf[len] = '\0';
#ifdef _WIN32
    int st = _pclose(fp);
    if (st != 0) {
        free(buf);
        return NULL;
    }
#else
    int st = pclose(fp);
    if (st == -1 || !WIFEXITED(st) || WEXITSTATUS(st) != 0) {
        free(buf);
        return NULL;
    }
#endif
    return nc_str_own(buf);
}

static inline int64_t nc_raw_proc_status(nc_str cmd) {
    if (!cmd || !nc_policy_cmd_allowed(cmd)) return -1;
#ifdef _WIN32
    FILE* fp = _popen(cmd, "rb");
#else
    FILE* fp = popen(cmd, "r");
#endif
    if (!fp) return -1;
    char sink[256];
    while (fread(sink, 1, sizeof(sink), fp) > 0) {}
#ifdef _WIN32
    int st = _pclose(fp);
    return (int64_t)st;
#else
    int st = pclose(fp);
    if (st == -1) return -1;
    if (WIFEXITED(st)) return (int64_t)WEXITSTATUS(st);
    return -1;
#endif
}

/* Net.Http stdlib helpers (Cross-platform HTTP/1.0 TCP + TLS curl client, requires uses [Net.Http]) */
#ifdef _WIN32
static inline size_t nc_win_append_quoted(char* dst, size_t pos, size_t cap, const char* s) {
    if (pos + 2 >= cap) return pos;
    dst[pos++] = '"';
    for (const char* p = s; p && *p; p++) {
        if (*p == '"' || *p == '\\') {
            if (pos + 2 >= cap) break;
            dst[pos++] = '\\';
        }
        if (pos + 2 >= cap) break;
        dst[pos++] = *p;
    }
    if (pos + 1 < cap) dst[pos++] = '"';
    dst[pos] = '\0';
    return pos;
}
#endif

static inline char* nc_raw_https_curl(nc_str method, nc_str url, nc_str body) {
    const char* rest = url + 8;
    const char* slash = strchr(rest, '/');
    const char* host_end = slash ? slash : rest + strlen(rest);
    const char* colon = NULL;
    for (const char* p = rest; p < host_end; p++) {
        if (*p == ':') { colon = p; break; }
    }
    char host[256];
    size_t host_len = (size_t)((colon ? colon : host_end) - rest);
    if (host_len == 0 || host_len >= sizeof(host)) return NULL;
    memcpy(host, rest, host_len);
    host[host_len] = '\0';
    if (!nc_policy_host_allowed(host)) return NULL;
#ifdef _WIN32
    SECURITY_ATTRIBUTES sa;
    memset(&sa, 0, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hRead = NULL, hWrite = NULL;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return NULL;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);
    size_t cmd_cap = strlen(url) * 2 + (body ? strlen(body) * 2 : 0) + 128;
    char* cmdline = (char*)malloc(cmd_cap);
    if (!cmdline) { CloseHandle(hRead); CloseHandle(hWrite); nc_oom(); }
    size_t pos = 0;
    if (body && strcmp(method, "POST") == 0) {
        pos += (size_t)snprintf(cmdline, cmd_cap, "curl.exe -fsSL -X POST -d ");
        pos = nc_win_append_quoted(cmdline, pos, cmd_cap, body);
        if (pos + 1 < cmd_cap) { cmdline[pos++] = ' '; cmdline[pos] = '\0'; }
        pos = nc_win_append_quoted(cmdline, pos, cmd_cap, url);
    } else {
        pos += (size_t)snprintf(cmdline, cmd_cap, "curl.exe -fsSL ");
        pos = nc_win_append_quoted(cmdline, pos, cmd_cap, url);
    }
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hWrite;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    BOOL ok = CreateProcessA(NULL, cmdline, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
    free(cmdline);
    CloseHandle(hWrite);
    if (!ok) { CloseHandle(hRead); return NULL; }
    size_t cap = 512, len = 0;
    char* buf = (char*)malloc(cap);
    if (!buf) { CloseHandle(hRead); WaitForSingleObject(pi.hProcess, INFINITE); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); nc_oom(); }
    for (;;) {
        if (len + 256 >= cap) {
            cap *= 2;
            char* nb = (char*)realloc(buf, cap);
            if (!nb) { free(buf); CloseHandle(hRead); WaitForSingleObject(pi.hProcess, INFINITE); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); nc_oom(); }
            buf = nb;
        }
        DWORD nread = 0;
        if (!ReadFile(hRead, buf + len, (DWORD)(cap - len - 1), &nread, NULL) || nread == 0) break;
        len += (size_t)nread;
    }
    CloseHandle(hRead);
    buf[len] = '\0';
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (exit_code != 0) { free(buf); return NULL; }
    return nc_str_own(buf);
#else
    int pfd[2];
    if (pipe(pfd) != 0) return NULL;
    pid_t pid = fork();
    if (pid < 0) { close(pfd[0]); close(pfd[1]); return NULL; }
    if (pid == 0) {
        close(pfd[0]);
        dup2(pfd[1], 1);
        close(pfd[1]);
        if (body && strcmp(method, "POST") == 0) {
            char* argv[] = { (char*)"curl", (char*)"-fsSL", (char*)"-X", (char*)"POST", (char*)"-d", (char*)body, (char*)url, NULL };
            execvp("curl", argv);
        } else {
            char* argv[] = { (char*)"curl", (char*)"-fsSL", (char*)url, NULL };
            execvp("curl", argv);
        }
        _exit(127);
    }
    close(pfd[1]);
    size_t cap = 512, len = 0;
    char* buf = (char*)malloc(cap);
    if (!buf) { close(pfd[0]); nc_oom(); }
    for (;;) {
        if (len + 256 >= cap) {
            cap *= 2;
            char* nb = (char*)realloc(buf, cap);
            if (!nb) { free(buf); close(pfd[0]); nc_oom(); }
            buf = nb;
        }
        long n = (long)read(pfd[0], buf + len, cap - len - 1);
        if (n <= 0) break;
        len += (size_t)n;
    }
    close(pfd[0]);
    buf[len] = '\0';
    int st = 0;
    waitpid(pid, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
        free(buf);
        return NULL;
    }
    return nc_str_own(buf);
#endif
}

static inline char* nc_raw_http_request(nc_str method, nc_str url, nc_str body) {
    if (!method || !url) return NULL;
    if (strncmp(url, "https://", 8) == 0) return nc_raw_https_curl(method, url, body);
    if (strncmp(url, "http://", 7) != 0) return NULL;
    nc_net_init();
    const char* rest = url + 7;
    const char* slash = strchr(rest, '/');
    const char* host_end = slash ? slash : rest + strlen(rest);
    const char* colon = NULL;
    for (const char* p = rest; p < host_end; p++) {
        if (*p == ':') { colon = p; break; }
    }
    char host[256];
    char port[16];
    size_t host_len = (size_t)((colon ? colon : host_end) - rest);
    if (host_len == 0 || host_len >= sizeof(host)) return NULL;
    memcpy(host, rest, host_len);
    host[host_len] = '\0';
    if (!nc_policy_host_allowed(host)) return NULL;
    if (colon) {
        size_t port_len = (size_t)(host_end - (colon + 1));
        if (port_len == 0 || port_len >= sizeof(port)) return NULL;
        memcpy(port, colon + 1, port_len);
        port[port_len] = '\0';
    } else {
        strcpy(port, "80");
    }
    const char* path = slash ? slash : "/";

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* res = NULL;
    if (getaddrinfo(host, port, &hints, &res) != 0 || !res) return NULL;

    nc_sock_t fd = NC_INVALID_SOCK;
    for (struct addrinfo* rp = res; rp != NULL; rp = rp->ai_next) {
        fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (fd == NC_INVALID_SOCK) continue;
        if (connect(fd, rp->ai_addr, (int)rp->ai_addrlen) == 0) break;
        nc_close_sock(fd);
        fd = NC_INVALID_SOCK;
    }
    freeaddrinfo(res);
    if (fd == NC_INVALID_SOCK) return NULL;

    size_t body_len = body ? strlen(body) : 0;
    size_t req_cap = strlen(method) + strlen(path) + strlen(host) + body_len + 256;
    char* req = (char*)malloc(req_cap);
    if (!req) { nc_close_sock(fd); nc_oom(); }
    int req_n = 0;
    if (body) {
        req_n = snprintf(req, req_cap,
            "%s %s HTTP/1.0\r\nHost: %s\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
            method, path, host, body_len, body);
    } else {
        req_n = snprintf(req, req_cap,
            "%s %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n",
            method, path, host);
    }
    if (req_n <= 0) { free(req); nc_close_sock(fd); return NULL; }
    size_t total_sent = 0;
    while (total_sent < (size_t)req_n) {
        long s = (long)send(fd, req + total_sent, (nc_io_len_t)((size_t)req_n - total_sent), 0);
        if (s <= 0) { free(req); nc_close_sock(fd); return NULL; }
        total_sent += (size_t)s;
    }
    free(req);

    size_t cap = 512;
    size_t len = 0;
    char* resp = (char*)malloc(cap);
    if (!resp) { nc_close_sock(fd); nc_oom(); }
    for (;;) {
        if (len + 256 >= cap) {
            cap *= 2;
            char* nr = (char*)realloc(resp, cap);
            if (!nr) { free(resp); nc_close_sock(fd); nc_oom(); }
            resp = nr;
        }
        long r = (long)recv(fd, resp + len, (nc_io_len_t)(cap - len - 1), 0);
        if (r < 0) { free(resp); nc_close_sock(fd); return NULL; }
        if (r == 0) break;
        len += (size_t)r;
    }
    nc_close_sock(fd);
    resp[len] = '\0';

    if (strncmp(resp, "HTTP/", 5) != 0) { free(resp); return NULL; }
    const char* sp = strchr(resp, ' ');
    if (!sp) { free(resp); return NULL; }
    int code = atoi(sp + 1);
    if (code < 200 || code >= 400) { free(resp); return NULL; }

    char* sep = strstr(resp, "\r\n\r\n");
    if (!sep) { free(resp); return NULL; }
    char* body_start = sep + 4;
    size_t out_len = strlen(body_start);
    char* out = (char*)malloc(out_len + 1);
    if (!out) { free(resp); nc_oom(); }
    memcpy(out, body_start, out_len + 1);
    free(resp);
    return nc_str_own(out);
}

static inline char* nc_raw_http_get(nc_str url) {
    return nc_raw_http_request("GET", url, NULL);
}

static inline char* nc_raw_http_post(nc_str url, nc_str body) {
    return nc_raw_http_request("POST", url, body ? body : "");
}


/* Key equality helpers for map[K, V] */
static inline bool nc_eq_i64(int64_t a, int64_t b) { return a == b; }
static inline bool nc_eq_bool(bool a, bool b) { return a == b; }
static inline bool nc_eq_str(nc_str a, nc_str b) {
    if (a == b) return true;
    if (!a || !b) return false;
    return strcmp(a, b) == 0;
}

/* SipHash-1-3 of a byte string, as 64 bits. Adapted from the SipHash reference
   implementation by Jean-Philippe Aumasson and Daniel J. Bernstein (CC0 / MIT,
   https://github.com/veorq/SipHash, commit 32d067603b93b47828700880649198e0bfbbcffa).
   See runtime/vendor/README.md for the changes. */
#ifndef NC_SIP_C_ROUNDS
#define NC_SIP_C_ROUNDS 1
#define NC_SIP_D_ROUNDS 3
#endif
#define NC_SIP_ROTL(x, b) (uint64_t)(((x) << (b)) | ((x) >> (64 - (b))))
#define NC_SIP_ROUND \
    do { \
        v0 += v1; v1 = NC_SIP_ROTL(v1, 13); v1 ^= v0; v0 = NC_SIP_ROTL(v0, 32); \
        v2 += v3; v3 = NC_SIP_ROTL(v3, 16); v3 ^= v2; \
        v0 += v3; v3 = NC_SIP_ROTL(v3, 21); v3 ^= v0; \
        v2 += v1; v1 = NC_SIP_ROTL(v1, 17); v1 ^= v2; v2 = NC_SIP_ROTL(v2, 32); \
    } while (0)

static inline uint64_t nc_siphash(const void* in, size_t inlen, uint64_t k0, uint64_t k1) {
    const unsigned char* ni = (const unsigned char*)in;
    uint64_t v0 = UINT64_C(0x736f6d6570736575) ^ k0;
    uint64_t v1 = UINT64_C(0x646f72616e646f6d) ^ k1;
    uint64_t v2 = UINT64_C(0x6c7967656e657261) ^ k0;
    uint64_t v3 = UINT64_C(0x7465646279746573) ^ k1;
    uint64_t b = ((uint64_t)inlen) << 56;
    size_t left = inlen & 7U;
    const unsigned char* end = ni + (inlen - left);
    int i;
    for (; ni != end; ni += 8) {
        uint64_t m = 0;
        for (i = 0; i < 8; i++) m |= ((uint64_t)ni[i]) << (8 * i);
        v3 ^= m;
        for (i = 0; i < NC_SIP_C_ROUNDS; i++) NC_SIP_ROUND;
        v0 ^= m;
    }
    for (i = 0; i < (int)left; i++) b |= ((uint64_t)ni[i]) << (8 * i);
    v3 ^= b;
    for (i = 0; i < NC_SIP_C_ROUNDS; i++) NC_SIP_ROUND;
    v0 ^= b;
    v2 ^= 0xff;
    for (i = 0; i < NC_SIP_D_ROUNDS; i++) NC_SIP_ROUND;
    return v0 ^ v1 ^ v2 ^ v3;
}

/* Hash index of map[K, V]. Entries stay in insertion order in one array; a map
   with more than NC_MAP_LINEAR_MAX entries also has an open-addressing index.
   A slot holds the hash in its upper 32 bits and the entry number plus one in
   its lower 32 bits; 0 is empty. The seed is random per process, so whoever
   chooses the keys cannot choose the collisions. */
#ifndef NC_MAP_LINEAR_MAX
#define NC_MAP_LINEAR_MAX 8
#endif
#define NC_MAP_MAX_LEN INT64_C(0x7fffffff)

static uint64_t nc_map_seed[2];

static inline void nc_map_seed_init(void) {
    nc_csprng_fill((uint8_t*)nc_map_seed, sizeof(nc_map_seed));
}

#ifdef _WIN32
static inline void nc_map_seed_once(void) {
    static volatile LONG state = 0;
    if (InterlockedCompareExchange(&state, 0, 0) == 2) return;
    if (InterlockedCompareExchange(&state, 1, 0) == 0) {
        nc_map_seed_init();
        InterlockedExchange(&state, 2);
    } else {
        while (InterlockedCompareExchange(&state, 0, 0) != 2) Sleep(0);
    }
}
#else
static inline void nc_map_seed_once(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    (void)pthread_once(&once, nc_map_seed_init);
}
#endif

static inline uint32_t nc_eq_i64_hash(int64_t key) {
    uint64_t x = (uint64_t)key ^ nc_map_seed[0];
    x *= UINT64_C(0xff51afd7ed558ccd);
    x ^= x >> 32;
    x += nc_map_seed[1];
    x *= UINT64_C(0xc4ceb9fe1a85ec53);
    return (uint32_t)(x >> 32);
}
static inline uint32_t nc_eq_bool_hash(bool key) { return nc_eq_i64_hash(key ? 1 : 0); }
static inline uint32_t nc_eq_str_hash(nc_str key) {
    return (uint32_t)nc_siphash(key ? key : "", key ? strlen(key) : 0, nc_map_seed[0], nc_map_seed[1]);
}

static inline uint64_t* nc_map_index_alloc(int64_t icap) {
    uint64_t* index = (uint64_t*)calloc((size_t)icap, sizeof(uint64_t));
    if (!index) nc_oom();
    return index;
}

static inline void nc_map_index_put(uint64_t* index, int64_t icap, uint64_t slot) {
    uint64_t mask = (uint64_t)icap - 1;
    uint64_t pos = (slot >> 32) & mask;
    while (index[pos]) pos = (pos + 1) & mask;
    index[pos] = slot;
}

/* The position of the slot for entry number `entry`, whose key hashes to `h`. */
static inline uint64_t nc_map_index_pos(const uint64_t* index, int64_t icap, uint32_t h, int64_t entry) {
    uint64_t mask = (uint64_t)icap - 1;
    uint64_t pos = h & mask;
    while ((uint32_t)index[pos] != (uint32_t)(entry + 1)) pos = (pos + 1) & mask;
    return pos;
}

/* Empties a slot and moves later slots of the same run back, so that lookups
   never need tombstones. */
static inline void nc_map_index_del(uint64_t* index, int64_t icap, uint64_t pos) {
    uint64_t mask = (uint64_t)icap - 1;
    uint64_t next = pos;
    for (;;) {
        next = (next + 1) & mask;
        if (!index[next]) break;
        uint64_t home = (index[next] >> 32) & mask;
        if (((next - home) & mask) >= ((next - pos) & mask)) {
            index[pos] = index[next];
            pos = next;
        }
    }
    index[pos] = 0;
}

/* Perceus-RC Map template: map[K, V] with unique in-place reuse & COW on shared rc > 1 */
#define NC_MAP_NEW_INC(NAME) \
    static inline NAME NAME##_new(void) { \
        NAME m = (NAME)malloc(sizeof(NAME##_buf)); \
        if (!m) nc_oom(); \
        m->hdr.rc = 1; \
        m->len = 0; \
        m->cap = 0; \
        m->entries = NULL; \
        m->index = NULL; \
        m->icap = 0; \
        NC_COUNT_LIVE(1); \
        return m; \
    } \
    static inline NAME NAME##_inc(NAME m) { \
        if (m) (void)nc_rc_add(&m->hdr.rc, 1); \
        return m; \
    }

#define NC_MAP_OPS(NAME, K, V, OPT_V, EQ_FN, KEY_INC, KEY_DEC, VAL_INC, VAL_DEC) \
    static inline NAME NAME##_ensure_unique(NAME m) { \
        if (nc_rc_is_unique(&m->hdr.rc)) { \
            NC_COUNT_REUSE(); \
            return m; \
        } \
        NAME copy = NAME##_new(); \
        if (m->len > 0) { \
            copy->cap = m->len; \
            copy->len = m->len; \
            copy->entries = (NAME##_entry*)malloc((size_t)m->len * sizeof(NAME##_entry)); \
            if (!copy->entries) nc_oom(); \
            for (int64_t i = 0; i < m->len; i++) { copy->entries[i] = m->entries[i]; KEY_INC(copy->entries[i].key); VAL_INC(copy->entries[i].val); } \
        } \
        if (m->index) { \
            copy->index = nc_map_index_alloc(m->icap); \
            copy->icap = m->icap; \
            memcpy(copy->index, m->index, (size_t)m->icap * sizeof(uint64_t)); \
        } \
        NAME##_dec(m); \
        return copy; \
    } \
    /* The entry number of `key`, or -1. */ \
    static inline int64_t NAME##_find(NAME m, K key) { \
        if (!m->index) { \
            for (int64_t i = 0; i < m->len; i++) { \
                if (EQ_FN(m->entries[i].key, key)) return i; \
            } \
            return -1; \
        } \
        uint32_t h = EQ_FN##_hash(key); \
        uint64_t mask = (uint64_t)m->icap - 1; \
        for (uint64_t pos = h & mask; m->index[pos]; pos = (pos + 1) & mask) { \
            uint64_t slot = m->index[pos]; \
            int64_t i = (int64_t)(uint32_t)slot - 1; \
            if ((uint32_t)(slot >> 32) == h && EQ_FN(m->entries[i].key, key)) return i; \
        } \
        return -1; \
    } \
    /* Adds the last entry to the index, building or doubling it when due. */ \
    static inline void NAME##_index_last(NAME m) { \
        if (!m->index) { \
            if (m->len <= NC_MAP_LINEAR_MAX) return; \
            nc_map_seed_once(); \
            int64_t icap = 16; \
            while (m->len * 4 > icap * 3) icap *= 2; \
            m->index = nc_map_index_alloc(icap); \
            m->icap = icap; \
            for (int64_t i = 0; i < m->len; i++) { \
                nc_map_index_put(m->index, icap, ((uint64_t)EQ_FN##_hash(m->entries[i].key) << 32) | (uint64_t)(i + 1)); \
            } \
            return; \
        } \
        if (m->len > NC_MAP_MAX_LEN) nc_oom(); \
        if (m->len * 4 > m->icap * 3) { \
            uint64_t* bigger = nc_map_index_alloc(m->icap * 2); \
            for (int64_t i = 0; i < m->icap; i++) { \
                if (m->index[i]) nc_map_index_put(bigger, m->icap * 2, m->index[i]); \
            } \
            free(m->index); \
            m->index = bigger; \
            m->icap *= 2; \
        } \
        nc_map_index_put(m->index, m->icap, ((uint64_t)EQ_FN##_hash(m->entries[m->len - 1].key) << 32) | (uint64_t)m->len); \
    } \
    static inline NAME NAME##_set(NAME m, K key, V val) { \
        /* Retained first: if val reaches m, m is then shared and gets copied. */ \
        VAL_INC(val); \
        m = NAME##_ensure_unique(m); \
        int64_t at = NAME##_find(m, key); \
        if (at >= 0) { \
            V old = m->entries[at].val; \
            m->entries[at].val = val; \
            VAL_DEC(old); \
            return m; \
        } \
        if (m->len >= m->cap) { \
            int64_t ncap = m->cap == 0 ? 4 : m->cap * 2; \
            NAME##_entry* nentries = (NAME##_entry*)realloc(m->entries, (size_t)ncap * sizeof(NAME##_entry)); \
            if (!nentries) nc_oom(); \
            m->entries = nentries; \
            m->cap = ncap; \
        } \
        KEY_INC(key); \
        m->entries[m->len].key = key; \
        m->entries[m->len].val = val; \
        m->len++; \
        NAME##_index_last(m); \
        return m; \
    } \
    static inline OPT_V NAME##_get(NAME m, K key) { \
        int64_t at = m ? NAME##_find(m, key) : -1; \
        if (at < 0) return OPT_V##_none(); \
        return OPT_V##_some(m->entries[at].val); \
    } \
    static inline bool NAME##_has(NAME m, K key) { \
        return m && NAME##_find(m, key) >= 0; \
    } \
    static inline OPT_V NAME##_remove(NAME* mp, K key) { \
        NAME m = *mp; \
        int64_t at = m ? NAME##_find(m, key) : -1; \
        if (at < 0) return OPT_V##_none(); \
        m = NAME##_ensure_unique(m); \
        *mp = m; \
        int64_t last = m->len - 1; \
        if (m->index) { \
            nc_map_index_del(m->index, m->icap, nc_map_index_pos(m->index, m->icap, EQ_FN##_hash(key), at)); \
            if (at != last) { \
                uint32_t h = EQ_FN##_hash(m->entries[last].key); \
                uint64_t pos = nc_map_index_pos(m->index, m->icap, h, last); \
                m->index[pos] = ((uint64_t)h << 32) | (uint64_t)(at + 1); \
            } \
        } \
        V old = m->entries[at].val; \
        KEY_DEC(m->entries[at].key); \
        m->entries[at] = m->entries[last]; \
        m->len--; \
        return OPT_V##_some(old); \
    } \
    static inline int64_t NAME##_len(NAME m) { \
        return m ? m->len : 0; \
    }

#define NC_DEFINE_MAP(NAME, K, V, OPT_V, EQ_FN, KEY_INC, KEY_DEC, VAL_INC, VAL_DEC) \
    typedef struct { \
        K key; \
        V val; \
    } NAME##_entry; \
    typedef struct { \
        nc_rc_hdr hdr; \
        int64_t len; \
        int64_t cap; \
        NAME##_entry* entries; \
        uint64_t* index; \
        int64_t icap; \
    } NAME##_buf; \
    typedef NAME##_buf* NAME; \
    NC_MAP_NEW_INC(NAME) \
    static inline void NAME##_dec(NAME m) { \
        if (!m) return; \
        if (nc_rc_add(&m->hdr.rc, -1) == 0) { \
            for (int64_t i = 0; i < m->len; i++) { KEY_DEC(m->entries[i].key); VAL_DEC(m->entries[i].val); } \
            free(m->entries); \
        free(m->index); \
            free(m); \
            NC_COUNT_LIVE(-1); \
        } \
    } \
    NC_MAP_OPS(NAME, K, V, OPT_V, EQ_FN, KEY_INC, KEY_DEC, VAL_INC, VAL_DEC)

/* map[...] of a recursive type: the handle is declared before the types that
   hold it, and release goes through a work list so depth uses no C stack. */
#define NC_DECLARE_MAP_HANDLE(NAME) \
    typedef struct NAME##_buf NAME##_buf; \
    typedef NAME##_buf* NAME; \
    static inline NAME NAME##_inc(NAME h); \
    static inline void NAME##_release(NAME h, nc_drop_node** list); \
    static inline void NAME##_dec(NAME h);

#define NC_DEFINE_MAP_REC(NAME, K, V, OPT_V, EQ_FN, KEY_INC, KEY_DEC, VAL_INC, VAL_DEC, VAL_RELEASE) \
    typedef struct { \
        K key; \
        V val; \
    } NAME##_entry; \
    struct NAME##_buf { \
        nc_drop_node drop; \
        nc_rc_hdr hdr; \
        int64_t len; \
        int64_t cap; \
        NAME##_entry* entries; \
        uint64_t* index; \
        int64_t icap; \
    }; \
    NC_MAP_NEW_INC(NAME) \
    static inline void NAME##_destroy(nc_drop_node* node, nc_drop_node** list) { \
        NAME m = (NAME)(void*)node; \
        for (int64_t i = 0; i < m->len; i++) { KEY_DEC(m->entries[i].key); VAL_RELEASE(m->entries[i].val, list); } \
        free(m->entries); \
        free(m->index); \
        free(m); \
        NC_COUNT_LIVE(-1); \
    } \
    static inline void NAME##_release(NAME m, nc_drop_node** list) { \
        if (!m || nc_rc_add(&m->hdr.rc, -1) != 0) return; \
        m->drop.destroy = NAME##_destroy; \
        m->drop.next = *list; \
        *list = &m->drop; \
    } \
    static inline void NAME##_dec(NAME m) { \
        nc_drop_node* list = NULL; \
        NAME##_release(m, &list); \
        nc_drop_drain(&list); \
    } \
    NC_MAP_OPS(NAME, K, V, OPT_V, EQ_FN, KEY_INC, KEY_DEC, VAL_INC, VAL_DEC)

/* === Scoped Arena Reclaimer for Long-Running Servers/Daemons (v2.1) === */
typedef struct nc_arena_node {
    struct nc_arena_node* prev;
    void* ptr;
    uint64_t id;
} nc_arena_node_t;

#if defined(_MSC_VER)
static __declspec(thread) nc_arena_node_t* nc_arena_head = NULL;
static __declspec(thread) uint64_t nc_arena_seq = 0;
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
static _Thread_local nc_arena_node_t* nc_arena_head = NULL;
static _Thread_local uint64_t nc_arena_seq = 0;
#else
static __thread nc_arena_node_t* nc_arena_head = NULL;
static __thread uint64_t nc_arena_seq = 0;
#endif

static inline uint64_t nc_arena_mark(void) {
    return nc_arena_seq;
}

static inline void* nc_arena_track(void* ptr) {
    if (!ptr) return NULL;
    nc_arena_node_t* node = (nc_arena_node_t*)malloc(sizeof(nc_arena_node_t));
    if (!node) return ptr;
    node->prev = nc_arena_head;
    node->ptr = ptr;
    node->id = ++nc_arena_seq;
    nc_arena_head = node;
    return ptr;
}

static inline void nc_arena_reset(uint64_t mark) {
    int freed = 0;
    while (nc_arena_head && nc_arena_head->id > mark) {
        nc_arena_node_t* n = nc_arena_head;
        nc_arena_head = n->prev;
        free(n->ptr);
        free(n);
        freed = 1;
    }
    if (freed) {
#if defined(_WIN32)
        InterlockedIncrement64((volatile LONG64*)&nc_str_rc_len_gen);
#elif defined(__GNUC__) || defined(__clang__)
        __atomic_fetch_add(&nc_str_rc_len_gen, 1U, __ATOMIC_RELEASE);
#else
        nc_str_rc_len_gen++;
#endif
    }
}


/* === NC_RT_SEC:SIGNALS_V21_BEGIN === */
#if !defined(NC_RT_SLIM) || defined(NC_RT_NEED_SIGNALS_V21)
/* === Cross-OS Signals & Practical Text/JSON Stdlib (v2.1) === */
#if defined(_WIN32)
static volatile LONG nc_sig_interrupted = 0;
static BOOL WINAPI nc_console_ctrl_handler(DWORD ctrl_type) {
    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT || ctrl_type == CTRL_CLOSE_EVENT) {
        InterlockedExchange(&nc_sig_interrupted, 1);
        return TRUE;
    }
    return FALSE;
}
static inline void nc_signal_trap_int(void) {
    SetConsoleCtrlHandler(nc_console_ctrl_handler, TRUE);
}
static inline bool nc_signal_interrupted(void) {
    return InterlockedCompareExchange(&nc_sig_interrupted, 0, 0) != 0;
}
#else
#include <signal.h>
static volatile sig_atomic_t nc_sig_interrupted = 0;
static void nc_posix_sig_handler(int sig) {
    (void)sig;
    nc_sig_interrupted = 1;
}
static inline void nc_signal_trap_int(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = nc_posix_sig_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; /* Clear SA_RESTART for instant shutdown wakeup */
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}
static inline bool nc_signal_interrupted(void) {
    return nc_sig_interrupted != 0;
}
#endif

static inline bool nc_str_ends_with(const char* s, const char* suffix) {
    if (!s || !suffix) return false;
    size_t slen = strlen(s);
    size_t xlen = strlen(suffix);
    if (xlen > slen) return false;
    return memcmp(s + (slen - xlen), suffix, xlen) == 0;
}

static inline const char* nc_json_escape(const char* s) {
    size_t len;
    char* out;
    if (!s || s[0] == '\0') return "";
    len = nc_jx_escape_len(s);
    out = (char*)malloc(len + 1u);
    if (!out) nc_oom();
    (void)nc_jx_escape_into(s, out);
    out[len] = '\0';
    return nc_str_own_cap(out, len, len + 1u);
}


#endif /* NC_RT_NEED_SIGNALS_V21 */
/* === NC_RT_SEC:SIGNALS_V21_END === */

/* === NC_RT_SEC:STDLIB_V26_BEGIN === */
#if !defined(NC_RT_SLIM) || defined(NC_RT_NEED_STDLIB_V26)
/* ============================================================================
 * v2.6 Practical Standard Library: JSON, CLI flags, UTC time (Strict C99)
 * ============================================================================ */

/* ---- JSON strict validation / typed access / encoder helpers ---- */

typedef struct {
    const char* p;
    int depth;
    int err;
} nc_jx_cur;

static inline void nc_jx_skip_ws(nc_jx_cur* c) {
    while (*c->p == ' ' || *c->p == '\t' || *c->p == '\n' || *c->p == '\r') c->p++;
}

static inline int nc_jx_hexval(char ch) {
    if (ch >= '0' && ch <= '9') return (int)(ch - '0');
    if (ch >= 'a' && ch <= 'f') return (int)(ch - 'a') + 10;
    if (ch >= 'A' && ch <= 'F') return (int)(ch - 'A') + 10;
    return -1;
}

static inline int nc_jx_string(nc_jx_cur* c) {
    if (*c->p != '"') { c->err = 1; return 0; }
    c->p++;
    for (;;) {
        unsigned char ch = (unsigned char)*c->p;
        if (ch == '\0') { c->err = 1; return 0; }
        if (ch == '"') { c->p++; return 1; }
        if (ch < 0x20u) { c->err = 1; return 0; }
        if (ch == '\\') {
            char e = c->p[1];
            if (e == '"' || e == '\\' || e == '/' || e == 'b' || e == 'f' || e == 'n' || e == 'r' || e == 't') {
                c->p += 2;
            } else if (e == 'u') {
                int k;
                for (k = 0; k < 4; k++) {
                    if (nc_jx_hexval(c->p[2 + k]) < 0) { c->err = 1; return 0; }
                }
                c->p += 6;
            } else {
                c->err = 1;
                return 0;
            }
        } else if (ch < 0x80u) {
            c->p++;
        } else {
            size_t n = nc_jx_utf8_len((const unsigned char*)c->p);
            if (n == 0u) { c->err = 1; return 0; }
            c->p += n;
        }
    }
}

static inline int nc_jx_number(nc_jx_cur* c) {
    const char* p = c->p;
    if (*p == '-') p++;
    if (*p == '0') {
        p++;
    } else if (*p >= '1' && *p <= '9') {
        while (*p >= '0' && *p <= '9') p++;
    } else {
        c->err = 1;
        return 0;
    }
    if (*p == '.') {
        p++;
        if (*p < '0' || *p > '9') { c->err = 1; return 0; }
        while (*p >= '0' && *p <= '9') p++;
    }
    if (*p == 'e' || *p == 'E') {
        p++;
        if (*p == '+' || *p == '-') p++;
        if (*p < '0' || *p > '9') { c->err = 1; return 0; }
        while (*p >= '0' && *p <= '9') p++;
    }
    c->p = p;
    return 1;
}

static inline int nc_jx_lit(nc_jx_cur* c, const char* lit) {
    size_t n = strlen(lit);
    if (strncmp(c->p, lit, n) != 0) { c->err = 1; return 0; }
    c->p += n;
    return 1;
}

static inline int nc_jx_value(nc_jx_cur* c) {
    char ch;
    if (c->err) return 0;
    nc_jx_skip_ws(c);
    ch = *c->p;
    if (ch == '"') return nc_jx_string(c);
    if (ch == '{') {
        if (c->depth >= NC_MAX_JSON_DEPTH) { c->err = 1; return 0; }
        c->depth++;
        c->p++;
        nc_jx_skip_ws(c);
        if (*c->p == '}') { c->p++; c->depth--; return 1; }
        for (;;) {
            nc_jx_skip_ws(c);
            if (*c->p != '"') { c->err = 1; return 0; }
            if (!nc_jx_string(c)) return 0;
            nc_jx_skip_ws(c);
            if (*c->p != ':') { c->err = 1; return 0; }
            c->p++;
            if (!nc_jx_value(c)) return 0;
            nc_jx_skip_ws(c);
            if (*c->p == ',') { c->p++; continue; }
            if (*c->p == '}') { c->p++; c->depth--; return 1; }
            c->err = 1;
            return 0;
        }
    }
    if (ch == '[') {
        if (c->depth >= NC_MAX_JSON_DEPTH) { c->err = 1; return 0; }
        c->depth++;
        c->p++;
        nc_jx_skip_ws(c);
        if (*c->p == ']') { c->p++; c->depth--; return 1; }
        for (;;) {
            if (!nc_jx_value(c)) return 0;
            nc_jx_skip_ws(c);
            if (*c->p == ',') { c->p++; continue; }
            if (*c->p == ']') { c->p++; c->depth--; return 1; }
            c->err = 1;
            return 0;
        }
    }
    if (ch == 't') return nc_jx_lit(c, "true");
    if (ch == 'f') return nc_jx_lit(c, "false");
    if (ch == 'n') return nc_jx_lit(c, "null");
    if (ch == '-' || (ch >= '0' && ch <= '9')) return nc_jx_number(c);
    c->err = 1;
    return 0;
}

static inline bool nc_raw_json_is_valid(const char* s) {
    nc_jx_cur c;
    if (!s) return false;
    if (!nc_check_max_bytes(s, (size_t)NC_MAX_PARSE_BYTES, NULL)) return false;
    c.p = s; c.depth = 0; c.err = 0;
    if (!nc_jx_value(&c)) return false;
    nc_jx_skip_ws(&c);
    return *c.p == '\0';
}

static inline unsigned nc_jx_hex4(const char* p) {
    return ((unsigned)nc_jx_hexval(p[0]) << 12)
        | ((unsigned)nc_jx_hexval(p[1]) << 8)
        | ((unsigned)nc_jx_hexval(p[2]) << 4)
        | (unsigned)nc_jx_hexval(p[3]);
}

static inline size_t nc_jx_put_utf8(char* out, uint32_t cp) {
    if (cp <= 0x7Fu) {
        out[0] = (char)cp;
        return 1u;
    }
    if (cp <= 0x7FFu) {
        out[0] = (char)(0xC0u | (cp >> 6));
        out[1] = (char)(0x80u | (cp & 0x3Fu));
        return 2u;
    }
    if (cp <= 0xFFFFu) {
        out[0] = (char)(0xE0u | (cp >> 12));
        out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (char)(0x80u | (cp & 0x3Fu));
        return 3u;
    }
    out[0] = (char)(0xF0u | (cp >> 18));
    out[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = (char)(0x80u | (cp & 0x3Fu));
    return 4u;
}

/* True when the validated string token [start, end) holds an escaped U+0000, which `str` cannot carry. */
static inline bool nc_jx_has_nul(const char* start, const char* end) {
    const char* p = start;
    while (p < end) {
        if (*p != '\\') { p++; continue; }
        if (end - p >= 6 && memcmp(p, "\\u0000", 6u) == 0) return true;
        p += 2;
    }
    return false;
}

/*
 * Decode a validated JSON string token [start, end) (both quotes included) into UTF-8.
 * U+0000 becomes U+FFFD, so that a key or value is never cut short.
 */
static inline char* nc_jx_decode_string(const char* start, const char* end) {
    size_t cap = (size_t)(end - start) + 1u;
    char* out = (char*)malloc(cap);
    size_t j = 0;
    const char* p = start + 1;
    const char* lim = end - 1;
    if (!out) nc_oom();
    while (p < lim) {
        unsigned char ch = (unsigned char)*p;
        if (ch != '\\') {
            out[j++] = (char)ch;
            p++;
            continue;
        }
        p++;
        if (p >= lim) break;
        {
            char e = *p++;
            switch (e) {
                case '"': out[j++] = '"'; break;
                case '\\': out[j++] = '\\'; break;
                case '/': out[j++] = '/'; break;
                case 'b': out[j++] = '\b'; break;
                case 'f': out[j++] = '\f'; break;
                case 'n': out[j++] = '\n'; break;
                case 'r': out[j++] = '\r'; break;
                case 't': out[j++] = '\t'; break;
                case 'u': {
                    uint32_t cp;
                    if (p + 4 > lim) { p = lim; out[j++] = '?'; break; }
                    cp = (uint32_t)nc_jx_hex4(p);
                    p += 4;
                    if (cp >= 0xD800u && cp <= 0xDBFFu && p + 6 <= lim && p[0] == '\\' && p[1] == 'u') {
                        uint32_t lo = (uint32_t)nc_jx_hex4(p + 2);
                        if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                            cp = 0x10000u + ((cp - 0xD800u) << 10) + (lo - 0xDC00u);
                            p += 6;
                        }
                    }
                    if (cp == 0u || (cp >= 0xD800u && cp <= 0xDFFFu)) cp = 0xFFFDu;
                    j += nc_jx_put_utf8(out + j, cp);
                    break;
                }
                default: out[j++] = '?'; break;
            }
        }
    }
    out[j] = '\0';
    return out;
}

/* Iterate the elements of a validated JSON array range [s, e).
 * Usage: init with nc_jx_arr_begin, then call nc_jx_arr_next until it
 * returns 0 (end) or -1 (malformed). Each 1 fills the element token range. */
typedef struct {
    const char* p;
    const char* e;
    int started;
    int done;
} nc_jx_arr_cur;

static inline int nc_jx_arr_begin(const char* s, const char* e, nc_jx_arr_cur* c) {
    if (!s || !e || !c || s >= e) return 0;
    c->p = s;
    c->e = e;
    c->started = 0;
    c->done = 0;
    return 1;
}

static inline int nc_jx_arr_next(nc_jx_arr_cur* c, const char** vs, const char** ve) {
    nc_jx_cur cur;
    if (!c || !vs || !ve || c->p > c->e) return -1;
    if (c->done) return 0;
    cur.p = c->p;
    cur.depth = 0;
    cur.err = 0;
    nc_jx_skip_ws(&cur);
    if (!c->started) {
        if (cur.p >= c->e || *cur.p != '[') return -1;
        cur.p++;
        c->started = 1;
        nc_jx_skip_ws(&cur);
        if (cur.p < c->e && *cur.p == ']') {
            c->p = cur.p + 1;
            c->done = 1;
            return 0;
        }
    } else {
        if (cur.p < c->e && *cur.p == ',') {
            cur.p++;
            nc_jx_skip_ws(&cur);
        } else if (cur.p < c->e && *cur.p == ']') {
            c->p = cur.p + 1;
            c->done = 1;
            return 0;
        } else {
            return -1;
        }
    }
    if (cur.p >= c->e) return -1;
    *vs = cur.p;
    if (!nc_jx_value(&cur)) return -1;
    *ve = cur.p;
    c->p = cur.p;
    return 1;
}

/* Iterate the key/value pairs of a validated JSON object range [s, e).
 * Usage: init with nc_jx_obj_begin, then call nc_jx_obj_next until it
 * returns 0 (end) or -1 (malformed). Each 1 fills key and value token ranges. */
typedef struct {
    const char* p;
    const char* e;
    int started;
    int done;
} nc_jx_obj_cur;

static inline int nc_jx_obj_begin(const char* s, const char* e, nc_jx_obj_cur* c) {
    if (!s || !e || !c || s >= e) return 0;
    c->p = s;
    c->e = e;
    c->started = 0;
    c->done = 0;
    return 1;
}

static inline int nc_jx_obj_next(
    nc_jx_obj_cur* c,
    const char** ks,
    const char** ke,
    const char** vs,
    const char** ve
) {
    nc_jx_cur cur;
    if (!c || !ks || !ke || !vs || !ve || c->p > c->e) return -1;
    if (c->done) return 0;
    cur.p = c->p;
    cur.depth = 0;
    cur.err = 0;
    nc_jx_skip_ws(&cur);
    if (!c->started) {
        if (cur.p >= c->e || *cur.p != '{') return -1;
        cur.p++;
        c->started = 1;
        nc_jx_skip_ws(&cur);
        if (cur.p < c->e && *cur.p == '}') {
            c->p = cur.p + 1;
            c->done = 1;
            return 0;
        }
    } else {
        if (cur.p < c->e && *cur.p == ',') {
            cur.p++;
            nc_jx_skip_ws(&cur);
        } else if (cur.p < c->e && *cur.p == '}') {
            c->p = cur.p + 1;
            c->done = 1;
            return 0;
        } else {
            return -1;
        }
    }
    if (cur.p >= c->e || *cur.p != '"') return -1;
    *ks = cur.p;
    if (!nc_jx_string(&cur) || cur.p > c->e) return -1;
    *ke = cur.p;
    nc_jx_skip_ws(&cur);
    if (cur.p >= c->e || *cur.p != ':') return -1;
    cur.p++;
    nc_jx_skip_ws(&cur);
    if (cur.p >= c->e) return -1;
    *vs = cur.p;
    if (!nc_jx_value(&cur) || cur.p > c->e) return -1;
    *ve = cur.p;
    c->p = cur.p;
    return 1;
}

/* Find a top-level object member. Assumes valid JSON; returns value token range. */
static inline int nc_jx_obj_find(const char* json, const char* key, const char** vs_out, const char** ve_out) {
    nc_jx_cur c;
    if (!json || !key) return 0;
    if (!nc_check_max_bytes(json, (size_t)NC_MAX_PARSE_BYTES, NULL)) return 0;
    c.p = json; c.depth = 0; c.err = 0;
    nc_jx_skip_ws(&c);
    if (*c.p != '{') return 0;
    c.p++;
    nc_jx_skip_ws(&c);
    if (*c.p == '}') return 0;
    for (;;) {
        const char* ks;
        const char* ke;
        const char* vs;
        const char* ve;
        char* kd;
        int match;
        nc_jx_skip_ws(&c);
        if (*c.p != '"') return 0;
        ks = c.p;
        if (!nc_jx_string(&c)) return 0;
        ke = c.p;
        nc_jx_skip_ws(&c);
        if (*c.p != ':') return 0;
        c.p++;
        nc_jx_skip_ws(&c);
        vs = c.p;
        if (!nc_jx_value(&c)) return 0;
        ve = c.p;
        kd = nc_jx_decode_string(ks, ke);
        match = strcmp(kd, key) == 0;
        free(kd);
        if (match) {
            if (vs_out) *vs_out = vs;
            if (ve_out) *ve_out = ve;
            return 1;
        }
        nc_jx_skip_ws(&c);
        if (*c.p == ',') { c.p++; continue; }
        return 0;
    }
}

static inline bool nc_raw_json_has_key(const char* json, const char* key) {
    const char *vs = NULL, *ve = NULL;
    if (!nc_raw_json_is_valid(json)) return false;
    return nc_jx_obj_find(json, key, &vs, &ve) != 0;
}

static inline char* nc_raw_json_get_str(const char* json, const char* key) {
    const char *vs = NULL, *ve = NULL;
    if (!nc_raw_json_is_valid(json)) return NULL;
    if (!nc_jx_obj_find(json, key, &vs, &ve)) return NULL;
    if (*vs != '"' || ve <= vs + 1 || *(ve - 1) != '"' || nc_jx_has_nul(vs, ve)) return NULL;
    return (char*)nc_arena_track(nc_jx_decode_string(vs, ve));
}

static inline int nc_jx_range_i64(const char* s, const char* e, int64_t* out) {
    const char* p = s;
    int neg = 0;
    uint64_t acc = 0;
    uint64_t limit;
    if (!s || !e || !out || s >= e) return 0;
    if (*p == '-') { neg = 1; p++; }
    if (p >= e) return 0;
    if (*p < '0' || *p > '9') return 0;
    if (*p == '0' && p + 1 < e) return 0; /* leading zero, fraction, or exponent */
    limit = neg ? ((uint64_t)INT64_MAX + 1u) : (uint64_t)INT64_MAX;
    for (; p < e; p++) {
        uint64_t d;
        if (*p < '0' || *p > '9') return 0; /* non-integer JSON number */
        d = (uint64_t)(*p - '0');
        if (acc > (limit - d) / 10u) return 0;
        acc = acc * 10u + d;
    }
    if (neg) {
        if (acc == (uint64_t)INT64_MAX + 1u) *out = INT64_MIN;
        else *out = -(int64_t)acc;
    } else {
        *out = (int64_t)acc;
    }
    return 1;
}

static inline int nc_jx_range_u64(const char* s, const char* e, uint64_t* out) {
    const char* p = s;
    uint64_t acc = 0;
    if (!s || !e || !out || s >= e) return 0;
    if (*p < '0' || *p > '9') return 0;
    if (*p == '0' && p + 1 < e) return 0; /* leading zero, fraction, or exponent */
    for (; p < e; p++) {
        uint64_t d;
        if (*p < '0' || *p > '9') return 0;
        d = (uint64_t)(*p - '0');
        if (acc > (UINT64_MAX - d) / 10ULL) return 0;
        acc = acc * 10ULL + d;
    }
    *out = acc;
    return 1;
}

static inline bool nc_raw_json_get_i64(const char* json, const char* key, int64_t* out) {
    const char *vs = NULL, *ve = NULL;
    if (!out || !nc_raw_json_is_valid(json)) return false;
    if (!nc_jx_obj_find(json, key, &vs, &ve)) return false;
    return nc_jx_range_i64(vs, ve, out) != 0;
}

static inline bool nc_raw_json_get_bool(const char* json, const char* key, bool* out) {
    const char *vs = NULL, *ve = NULL;
    size_t n;
    if (!out || !nc_raw_json_is_valid(json)) return false;
    if (!nc_jx_obj_find(json, key, &vs, &ve)) return false;
    n = (size_t)(ve - vs);
    if (n == 4u && memcmp(vs, "true", 4u) == 0) { *out = true; return true; }
    if (n == 5u && memcmp(vs, "false", 5u) == 0) { *out = false; return true; }
    return false;
}

static inline bool nc_raw_json_array_len(const char* json, int64_t* out) {
    nc_jx_cur c;
    int64_t n = 0;
    if (!out || !nc_raw_json_is_valid(json)) return false;
    c.p = json; c.depth = 0; c.err = 0;
    nc_jx_skip_ws(&c);
    if (*c.p != '[') return false;
    c.p++;
    nc_jx_skip_ws(&c);
    if (*c.p == ']') { *out = 0; return true; }
    for (;;) {
        if (!nc_jx_value(&c)) return false;
        n++;
        nc_jx_skip_ws(&c);
        if (*c.p == ',') { c.p++; continue; }
        if (*c.p == ']') { *out = n; return true; }
        return false;
    }
}

static inline char* nc_raw_json_array_at(const char* json, int64_t idx) {
    nc_jx_cur c;
    int64_t i = 0;
    if (!json || idx < 0) return NULL;
    if (!nc_raw_json_is_valid(json)) return NULL;
    c.p = json; c.depth = 0; c.err = 0;
    nc_jx_skip_ws(&c);
    if (*c.p != '[') return NULL;
    c.p++;
    nc_jx_skip_ws(&c);
    if (*c.p == ']') return NULL;
    for (;;) {
        const char* vs;
        const char* ve;
        nc_jx_skip_ws(&c);
        vs = c.p;
        if (!nc_jx_value(&c)) return NULL;
        ve = c.p;
        if (i == idx) {
            size_t n = (size_t)(ve - vs);
            char* out = (char*)nc_arena_track(malloc(n + 1u));
            if (!out) nc_oom();
            memcpy(out, vs, n);
            out[n] = '\0';
            return out;
        }
        i++;
        nc_jx_skip_ws(&c);
        if (*c.p == ',') { c.p++; continue; }
        return NULL;
    }
}

static inline char* nc_raw_json_quote(const char* s) {
    size_t len;
    char* out;
    if (!s || s[0] == '\0') return (char*)"\"\"";
    len = nc_jx_escape_len(s);
    out = (char*)malloc(len + 3u);
    if (!out) nc_oom();
    out[0] = '"';
    (void)nc_jx_escape_into(s, out + 1u);
    out[len + 1u] = '"';
    out[len + 2u] = '\0';
    return nc_str_own_cap(out, len + 2u, len + 3u);
}

static inline const char* nc_raw_json_encode_bool(bool b) {
    return b ? "true" : "false";
}

static inline const char* nc_raw_json_array_build(const char* const* items, int64_t n) {
    size_t total = 2u;
    int64_t i;
    char* out;
    size_t j = 0;
    if (n < 0) n = 0;
    if (!items) n = 0;
    for (i = 0; i < n; i++) {
        const char* it = items[i] ? items[i] : "null";
        total += strlen(it) + (i > 0 ? 1u : 0u);
    }
    out = (char*)malloc(total + 1u);
    if (!out) nc_oom();
    out[j++] = '[';
    for (i = 0; i < n; i++) {
        const char* it = items[i] ? items[i] : "null";
        size_t il = strlen(it);
        if (i > 0) out[j++] = ',';
        memcpy(out + j, it, il);
        j += il;
    }
    out[j++] = ']';
    out[j] = '\0';
    return nc_str_own_cap(out, j, total + 1u);
}

static inline const char* nc_raw_json_object_build(const char* const* keys, const char* const* vals, int64_t n) {
    size_t total = 2u;
    int64_t i;
    char* out;
    size_t j = 0;
    if (n < 0) n = 0;
    if (!keys || !vals) n = 0;
    for (i = 0; i < n; i++) {
        const char* k = keys[i] ? keys[i] : "";
        const char* v = vals[i] ? vals[i] : "null";
        total += nc_jx_escape_len(k) + 2u + 2u + strlen(v) + (i > 0 ? 1u : 0u);
    }
    out = (char*)malloc(total + 1u);
    if (!out) nc_oom();
    out[j++] = '{';
    for (i = 0; i < n; i++) {
        const char* k = keys[i] ? keys[i] : "";
        const char* v = vals[i] ? vals[i] : "null";
        size_t vl = strlen(v);
        if (i > 0) out[j++] = ',';
        out[j++] = '"';
        j += nc_jx_escape_into(k, out + j);
        out[j++] = '"';
        out[j++] = ':';
        memcpy(out + j, v, vl);
        j += vl;
    }
    out[j++] = '}';
    out[j] = '\0';
    return nc_str_own_cap(out, j, total + 1u);
}

static inline size_t nc_jx_fmt_i64_into(int64_t n, char* out) {
    char tmp[32];
    size_t pos = sizeof(tmp);
    int neg = (n < 0);
    uint64_t u = neg ? ((uint64_t)(-(n + 1)) + 1ULL) : (uint64_t)n;
    do {
        tmp[--pos] = (char)('0' + (u % 10ULL));
        u /= 10ULL;
    } while (u != 0ULL);
    if (neg) tmp[--pos] = '-';
    size_t len = sizeof(tmp) - pos;
    memcpy(out, tmp + pos, len);
    return len;
}

static inline const char* nc_raw_json_field_raw(const char* key, const char* raw_val) {
    const char* k = key ? key : "";
    const char* v = raw_val ? raw_val : "null";
    size_t kl = nc_jx_escape_len(k);
    size_t vl = strlen(v);
    size_t cap = kl + 3u + vl + 1u;
    char* out = (char*)malloc(cap);
    if (!out) nc_oom();
    size_t j = 0u;
    out[j++] = '"';
    j += nc_jx_escape_into(k, out + j);
    out[j++] = '"';
    out[j++] = ':';
    memcpy(out + j, v, vl);
    j += vl;
    out[j] = '\0';
    return nc_str_own_cap(out, j, cap);
}

static inline const char* nc_raw_json_field_str(const char* key, const char* val) {
    const char* k = key ? key : "";
    const char* v = val ? val : "";
    size_t kl = nc_jx_escape_len(k);
    size_t vl = nc_jx_escape_len(v);
    size_t cap = kl + 3u + vl + 2u + 1u;
    char* out = (char*)malloc(cap);
    if (!out) nc_oom();
    size_t j = 0u;
    out[j++] = '"';
    j += nc_jx_escape_into(k, out + j);
    out[j++] = '"';
    out[j++] = ':';
    out[j++] = '"';
    j += nc_jx_escape_into(v, out + j);
    out[j++] = '"';
    out[j] = '\0';
    return nc_str_own_cap(out, j, cap);
}

static inline const char* nc_raw_json_field_i64(const char* key, int64_t val) {
    const char* k = key ? key : "";
    size_t kl = nc_jx_escape_len(k);
    size_t cap = kl + 3u + 21u + 1u;
    char* out = (char*)malloc(cap);
    if (!out) nc_oom();
    size_t j = 0u;
    out[j++] = '"';
    j += nc_jx_escape_into(k, out + j);
    out[j++] = '"';
    out[j++] = ':';
    j += nc_jx_fmt_i64_into(val, out + j);
    out[j] = '\0';
    return nc_str_own_cap(out, j, cap);
}

static inline const char* nc_raw_json_field_bool(const char* key, bool val) {
    const char* k = key ? key : "";
    const char* b = val ? "true" : "false";
    size_t bl = val ? 4u : 5u;
    size_t kl = nc_jx_escape_len(k);
    size_t cap = kl + 3u + bl + 1u;
    char* out = (char*)malloc(cap);
    if (!out) nc_oom();
    size_t j = 0u;
    out[j++] = '"';
    j += nc_jx_escape_into(k, out + j);
    out[j++] = '"';
    out[j++] = ':';
    memcpy(out + j, b, bl);
    j += bl;
    out[j] = '\0';
    return nc_str_own_cap(out, j, cap);
}

static inline const char* nc_raw_json_object_1(const char* f1) {
    const char* s1 = f1 ? f1 : "";
    size_t l1 = strlen(s1);
    size_t cap = l1 + 3u;
    char* out = (char*)malloc(cap);
    if (!out) nc_oom();
    out[0] = '{';
    memcpy(out + 1u, s1, l1);
    out[1u + l1] = '}';
    out[2u + l1] = '\0';
    return nc_str_own_cap(out, l1 + 2u, cap);
}

static inline const char* nc_raw_json_object_2(const char* f1, const char* f2) {
    const char* s1 = f1 ? f1 : "";
    const char* s2 = f2 ? f2 : "";
    size_t l1 = strlen(s1);
    size_t l2 = strlen(s2);
    size_t cap = l1 + l2 + 4u;
    char* out = (char*)malloc(cap);
    if (!out) nc_oom();
    size_t j = 0u;
    out[j++] = '{';
    memcpy(out + j, s1, l1); j += l1;
    out[j++] = ',';
    memcpy(out + j, s2, l2); j += l2;
    out[j++] = '}';
    out[j] = '\0';
    return nc_str_own_cap(out, j, cap);
}

static inline const char* nc_raw_json_object_3(const char* f1, const char* f2, const char* f3) {
    const char* s1 = f1 ? f1 : "";
    const char* s2 = f2 ? f2 : "";
    const char* s3 = f3 ? f3 : "";
    size_t l1 = strlen(s1);
    size_t l2 = strlen(s2);
    size_t l3 = strlen(s3);
    size_t cap = l1 + l2 + l3 + 5u;
    char* out = (char*)malloc(cap);
    if (!out) nc_oom();
    size_t j = 0u;
    out[j++] = '{';
    memcpy(out + j, s1, l1); j += l1;
    out[j++] = ',';
    memcpy(out + j, s2, l2); j += l2;
    out[j++] = ',';
    memcpy(out + j, s3, l3); j += l3;
    out[j++] = '}';
    out[j] = '\0';
    return nc_str_own_cap(out, j, cap);
}

/* ---- CLI flag helpers (reads process argv, requires Env capability) ---- */

static inline const char* nc_cli_strip_dashes(const char* name) {
    if (!name) return NULL;
    while (*name == '-') name++;
    return name;
}

static inline int nc_cli_name_valid(const char* n) {
    const char* p;
    if (!n || !*n) return 0;
    for (p = n; *p; p++) {
        if (*p == '=' || *p == ' ' || *p == '\t') return 0;
    }
    return 1;
}

static inline char* nc_raw_cli_flag(const char* name) {
    const char* n = nc_cli_strip_dashes(name);
    size_t nlen;
    int i;
    if (!nc_cli_name_valid(n)) return NULL;
    nlen = strlen(n);
    for (i = 1; i < nc_g_argc; i++) {
        const char* a = nc_g_argv[i];
        const char* rest;
        const char* val = NULL;
        if (!a || strncmp(a, "--", 2) != 0) continue;
        rest = a + 2;
        if (strncmp(rest, n, nlen) != 0) continue;
        if (rest[nlen] == '=') {
            val = rest + nlen + 1;
        } else if (rest[nlen] == '\0') {
            if (i + 1 < nc_g_argc && nc_g_argv[i + 1] && strncmp(nc_g_argv[i + 1], "--", 2) != 0) {
                val = nc_g_argv[i + 1];
            } else {
                val = "";
            }
        } else {
            continue;
        }
        {
            size_t vl = strlen(val);
            char* out = (char*)nc_arena_track(malloc(vl + 1u));
            if (!out) nc_oom();
            memcpy(out, val, vl + 1u);
            return out;
        }
    }
    return NULL;
}

static inline bool nc_raw_cli_has_flag(const char* name) {
    const char* n = nc_cli_strip_dashes(name);
    size_t nlen;
    int i;
    if (!nc_cli_name_valid(n)) return false;
    nlen = strlen(n);
    for (i = 1; i < nc_g_argc; i++) {
        const char* a = nc_g_argv[i];
        if (!a || strncmp(a, "--", 2) != 0) continue;
        a += 2;
        if (strncmp(a, n, nlen) == 0 && (a[nlen] == '\0' || a[nlen] == '=')) return true;
    }
    return false;
}

/* ---- UTC datetime formatting/parsing (proleptic Gregorian, no OS TZ APIs) ---- */

static inline int64_t nc_floor_div_i64(int64_t a, int64_t b) {
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) q -= 1;
    return q;
}

#if !defined(NC_RT_SLIM) || defined(NC_RT_NEED_REGEX_TIME_V24)
static inline const char* nc_raw_time_format_utc(int64_t ms, const char* fmt) {
    int64_t days;
    int64_t rem;
    int64_t y = 0;
    unsigned mo = 0, da = 0, hh, mi, ss;
    size_t cap, j = 0;
    char* out;
    const char* p;
    if (!fmt) fmt = "";
    days = ms / 86400000LL;
    rem = ms % 86400000LL;
    if (rem < 0) { days -= 1; rem += 86400000LL; }
    nc_civil_from_days(days, &y, &mo, &da);
    hh = (unsigned)(rem / 3600000LL);
    mi = (unsigned)((rem / 60000LL) % 60LL);
    ss = (unsigned)((rem / 1000LL) % 60LL);
    cap = strlen(fmt) * 24u + 32u;
    out = (char*)nc_arena_track(malloc(cap));
    if (!out) nc_oom();
    for (p = fmt; *p; p++) {
        if (*p != '%') { out[j++] = *p; continue; }
        p++;
        if (!*p) { out[j++] = '%'; break; }
        switch (*p) {
            case '%': out[j++] = '%'; break;
            case 'Y':
                if (y >= 0 && y <= 9999) {
                    nc_write_4d(out + j, (unsigned)y);
                    j += 4u;
                } else {
                    int w = snprintf(out + j, cap - j, "%lld", (long long)y);
                    if (w > 0) j += (size_t)w;
                }
                break;
            case 'y': {
                int yy = (int)(((y % 100) + 100) % 100);
                nc_write_2d(out + j, (unsigned)yy);
                j += 2u;
                break;
            }
            case 'm': nc_write_2d(out + j, mo); j += 2u; break;
            case 'd': nc_write_2d(out + j, da); j += 2u; break;
            case 'H': nc_write_2d(out + j, hh); j += 2u; break;
            case 'M': nc_write_2d(out + j, mi); j += 2u; break;
            case 'S': nc_write_2d(out + j, ss); j += 2u; break;
            case 's': {
                int w = snprintf(out + j, cap - j, "%lld", (long long)nc_floor_div_i64(ms, 1000LL));
                if (w > 0) j += (size_t)w;
                break;
            }
            default:
                out[j++] = '%';
                out[j++] = *p;
                break;
        }
    }
    out[j] = '\0';
    return out;
}

static inline bool nc_raw_time_parse_utc(const char* s, int64_t* out_ms) {
    static const unsigned mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    size_t len, pos;
    unsigned y = 0, mo = 0, da = 0, hh = 0, mi = 0, ss = 0, frac_ms = 0, max_d;
    int leap;
    int64_t off_sec = 0;
    int64_t days, sec;
    if (!s || !out_ms) return false;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' || s[len - 1] == '\r' || s[len - 1] == '\n')) len--;
    if (len < 10u) return false;
    if (s[4] != '-' || s[7] != '-') return false;
    if (!nc_parse_nd(s, 4u, &y) || !nc_parse_nd(s + 5, 2u, &mo) || !nc_parse_nd(s + 8, 2u, &da)) return false;
    if (y < 1u || y > 9999u || mo < 1u || mo > 12u) return false;
    max_d = mdays[mo - 1u];
    leap = ((y % 4u == 0u) && (y % 100u != 0u)) || (y % 400u == 0u);
    if (mo == 2u && leap) max_d = 29u;
    if (da < 1u || da > max_d) return false;
    pos = 10u;
    if (pos < len) {
        if (s[pos] != 'T' && s[pos] != 't' && s[pos] != ' ') return false;
        pos++;
        if (len - pos < 8u) return false;
        if (s[pos + 2] != ':' || s[pos + 5] != ':') return false;
        if (!nc_parse_nd(s + pos, 2u, &hh) || !nc_parse_nd(s + pos + 3, 2u, &mi) || !nc_parse_nd(s + pos + 6, 2u, &ss)) return false;
        if (hh > 23u || mi > 59u || ss > 59u) return false;
        pos += 8u;
        if (pos < len && s[pos] == '.') {
            size_t digits = 0;
            pos++;
            while (pos < len && s[pos] >= '0' && s[pos] <= '9') {
                if (digits < 3u) frac_ms = frac_ms * 10u + (unsigned)(s[pos] - '0');
                digits++;
                pos++;
            }
            if (digits == 0u) return false;
            if (digits == 1u) frac_ms *= 100u;
            else if (digits == 2u) frac_ms *= 10u;
        }
        if (pos < len) {
            if (s[pos] == 'Z' || s[pos] == 'z') {
                pos++;
            } else if (s[pos] == '+' || s[pos] == '-') {
                unsigned oh = 0, om = 0;
                if (len - pos != 6u || s[pos + 3] != ':') return false;
                if (!nc_parse_nd(s + pos + 1, 2u, &oh) || !nc_parse_nd(s + pos + 4, 2u, &om)) return false;
                if (oh > 23u || om > 59u) return false;
                off_sec = (int64_t)(oh * 3600u + om * 60u);
                if (s[pos] == '-') off_sec = -off_sec;
                pos += 6u;
            }
        }
    }
    if (pos != len) return false;
    days = nc_days_from_civil((int64_t)y, mo, da);
    sec = days * 86400LL + (int64_t)(hh * 3600u + mi * 60u + ss) - off_sec;
    *out_ms = sec * 1000LL + (int64_t)frac_ms;
    return true;
}
#endif /* NC_RT_NEED_REGEX_TIME_V24 */

static inline int64_t nc_clock_now_s(void) {
    int64_t ms = nc_clock_now_ms();
    int64_t q = ms / 1000LL;
    if (ms % 1000LL < 0) q -= 1;
    return q;
}

static inline int64_t nc_clock_now_ns(void) {
    char* rep = nc_trace_replay_next("CLOCK");
    if (rep) {
        int64_t rv = (int64_t)strtoll(rep, NULL, 10);
        free(rep);
        return rv;
    }
    {
        int64_t now_ns = 0;
#ifdef _WIN32
        FILETIME ft;
        ULARGE_INTEGER uli;
        uint64_t ticks;
        GetSystemTimeAsFileTime(&ft);
        uli.LowPart = ft.dwLowDateTime;
        uli.HighPart = ft.dwHighDateTime;
        ticks = (uint64_t)uli.QuadPart;
        if (ticks >= 116444736000000000ULL) {
            now_ns = (int64_t)((ticks - 116444736000000000ULL) * 100ULL);
        }
#else
        struct timespec ts;
        if (clock_gettime(CLOCK_REALTIME, &ts) == 0) {
            now_ns = (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
        }
#endif
        {
            char buf[32];
            snprintf(buf, sizeof(buf), "%lld", (long long)now_ns);
            nc_trace_record_line("CLOCK", buf);
        }
        return now_ns;
    }
}

/* ---- Remaining Practical Stdlib Helpers (fs_list_dir, CSV/TOML encoders, TZ, HTTP router, WebSocket) ---- */

static int nc_cstr_ptr_cmp(const void* a, const void* b) {
    const char* sa = *(const char* const*)a;
    const char* sb = *(const char* const*)b;
    return strcmp(sa, sb);
}

static inline char* nc_raw_fs_list_dir(nc_str path) {
    if (!path || path[0] == '\0' || !nc_policy_path_allowed(path)) return NULL;
    char** names = NULL;
    size_t count = 0U, cap = 0U;
    size_t total_len = 0U;
#ifdef _WIN32
    size_t plen = strlen(path);
    int need_sep = (plen > 0U && path[plen - 1U] != '\\' && path[plen - 1U] != '/');
    char* pat = (char*)malloc(plen + (need_sep ? 2U : 1U) + 1U);
    if (!pat) nc_oom();
    memcpy(pat, path, plen);
    size_t pos = plen;
    if (need_sep) pat[pos++] = '\\';
    pat[pos++] = '*';
    pat[pos] = '\0';
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    do {
        const char* name = fd.cFileName;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        size_t nlen = strlen(name);
        char* dup = (char*)malloc(nlen + 1U);
        if (!dup) nc_oom();
        memcpy(dup, name, nlen + 1U);
        if (count == cap) {
            cap = cap == 0U ? 16U : cap * 2U;
            char** nn = (char**)realloc(names, cap * sizeof(char*));
            if (!nn) nc_oom();
            names = nn;
        }
        names[count++] = dup;
        total_len += nlen + 1U;
    } while (FindNextFileA(h, &fd) != 0);
    FindClose(h);
#else
    DIR* dir = opendir(path);
    if (!dir) return NULL;
    struct dirent* ent;
    while ((ent = readdir(dir)) != NULL) {
        const char* name = ent->d_name;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        size_t nlen = strlen(name);
        char* dup = (char*)malloc(nlen + 1U);
        if (!dup) nc_oom();
        memcpy(dup, name, nlen + 1U);
        if (count == cap) {
            cap = cap == 0U ? 16U : cap * 2U;
            char** nn = (char**)realloc(names, cap * sizeof(char*));
            if (!nn) nc_oom();
            names = nn;
        }
        names[count++] = dup;
        total_len += nlen + 1U;
    }
    closedir(dir);
#endif
    if (count > 1U) {
        qsort(names, count, sizeof(char*), nc_cstr_ptr_cmp);
    }
    char* out = (char*)nc_arena_track(malloc(total_len + 1U));
    if (!out) nc_oom();
    size_t j = 0U;
    for (size_t i = 0U; i < count; i++) {
        size_t nlen = strlen(names[i]);
        if (i > 0U) out[j++] = '\n';
        memcpy(out + j, names[i], nlen);
        j += nlen;
        free(names[i]);
    }
    out[j] = '\0';
    free(names);
    return out;
}

static inline nc_str nc_csv_escape_field(nc_str field) {
    const char* s = field ? field : "";
    bool needs_quote = false;
    size_t len = 0U, extra = 0U;
    for (const char* p = s; *p; p++) {
        len++;
        if (*p == ',' || *p == '\n' || *p == '\r') needs_quote = true;
        if (*p == '"') { needs_quote = true; extra++; }
    }
    if (!needs_quote) {
        char* out = (char*)nc_arena_track(malloc(len + 1U));
        if (!out) nc_oom();
        memcpy(out, s, len + 1U);
        return out;
    }
    char* out = (char*)nc_arena_track(malloc(len + extra + 3U));
    if (!out) nc_oom();
    size_t j = 0U;
    out[j++] = '"';
    for (const char* p = s; *p; p++) {
        if (*p == '"') out[j++] = '"';
        out[j++] = *p;
    }
    out[j++] = '"';
    out[j] = '\0';
    return out;
}

static inline nc_str nc_toml_encode_str(nc_str val) {
    static const char hex[] = "0123456789abcdef";
    const unsigned char* s = (const unsigned char*)(val ? val : "");
    size_t cap = 2U;
    for (const unsigned char* p = s; *p; p++) {
        if (*p == '\\' || *p == '"' || *p == '\n' || *p == '\r' || *p == '\t' || *p == '\b' || *p == '\f') cap += 2U;
        else if (*p < 0x20U || *p == 0x7FU) cap += 6U;
        else cap += 1U;
    }
    char* out = (char*)nc_arena_track(malloc(cap + 1U));
    if (!out) nc_oom();
    size_t j = 0U;
    out[j++] = '"';
    for (const unsigned char* p = s; *p; p++) {
        switch (*p) {
            case '\\': out[j++] = '\\'; out[j++] = '\\'; break;
            case '"':  out[j++] = '\\'; out[j++] = '"';  break;
            case '\n': out[j++] = '\\'; out[j++] = 'n';  break;
            case '\r': out[j++] = '\\'; out[j++] = 'r';  break;
            case '\t': out[j++] = '\\'; out[j++] = 't';  break;
            case '\b': out[j++] = '\\'; out[j++] = 'b';  break;
            case '\f': out[j++] = '\\'; out[j++] = 'f';  break;
            default:
                if (*p < 0x20U || *p == 0x7FU) {
                    out[j++] = '\\'; out[j++] = 'u';
                    out[j++] = '0'; out[j++] = '0';
                    out[j++] = hex[(*p >> 4U) & 0x0FU];
                    out[j++] = hex[*p & 0x0FU];
                } else {
                    out[j++] = (char)*p;
                }
                break;
        }
    }
    out[j++] = '"';
    out[j] = '\0';
    return out;
}

static inline bool nc_csv_field_needs_quote(const char* s, size_t max_bytes, size_t* out_len, size_t* out_extra, bool* out_quote) {
    size_t len = 0U, extra = 0U;
    bool needs_quote = false;
    for (const char* p = s; *p; p++) {
        if (len >= max_bytes) return false;
        len++;
        if (*p == ',' || *p == '\n' || *p == '\r') needs_quote = true;
        if (*p == '"') { needs_quote = true; extra++; }
    }
    if (needs_quote) {
        if (max_bytes < 2U) return false;
        if (extra > max_bytes - len) return false;
        if (len + extra > max_bytes - 2U) return false;
    }
    *out_len = len;
    *out_extra = extra;
    *out_quote = needs_quote;
    return true;
}

static inline size_t nc_csv_write_field_buf(char* dst, const char* s, size_t len, bool needs_quote) {
    if (!needs_quote) {
        if (len > 0U) memcpy(dst, s, len);
        return len;
    }
    size_t j = 0U;
    dst[j++] = '"';
    for (const char* p = s; *p; p++) {
        if (*p == '"') dst[j++] = '"';
        dst[j++] = *p;
    }
    dst[j++] = '"';
    return j;
}

static inline nc_str nc_raw_csv_encode_field(nc_str s) {
    const char* p = s ? s : "";
    const size_t max_b = (size_t)NC_MAX_PARSE_BYTES;
    size_t len = 0U, extra = 0U;
    bool needs_quote = false;
    if (!nc_csv_field_needs_quote(p, max_b, &len, &extra, &needs_quote)) return NULL;
    size_t out_len = needs_quote ? (len + extra + 2U) : len;
    char* out = (char*)malloc(out_len + 1U);
    if (!out) nc_oom();
    size_t j = nc_csv_write_field_buf(out, p, len, needs_quote);
    out[j] = '\0';
    return nc_str_own(out);
}

static inline nc_str nc_raw_csv_encode_row(const char* const* fields, int64_t count) {
    if (count < 0 || count > (int64_t)NC_MAX_CSV_COLS) return NULL;
    if (count > 0 && !fields) return NULL;
    if (count == 0) {
        char* out = (char*)malloc(1U);
        if (!out) nc_oom();
        out[0] = '\0';
        return nc_str_own(out);
    }
    const size_t max_b = (size_t)NC_MAX_PARSE_BYTES;
    size_t total = 0U;
    for (int64_t i = 0; i < count; i++) {
        if (i > 0) {
            if (total >= max_b) return NULL;
            total += 1U;
        }
        const char* f = fields[i] ? fields[i] : "";
        size_t len = 0U, extra = 0U;
        bool needs_quote = false;
        if (!nc_csv_field_needs_quote(f, max_b - total, &len, &extra, &needs_quote)) return NULL;
        total += needs_quote ? (len + extra + 2U) : len;
    }
    char* out = (char*)malloc(total + 1U);
    if (!out) nc_oom();
    size_t pos = 0U;
    for (int64_t i = 0; i < count; i++) {
        if (i > 0) out[pos++] = ',';
        const char* f = fields[i] ? fields[i] : "";
        size_t len = 0U;
        bool needs_quote = false;
        for (const char* p = f; *p; p++) {
            len++;
            if (*p == ',' || *p == '\n' || *p == '\r' || *p == '"') needs_quote = true;
        }
        pos += nc_csv_write_field_buf(out + pos, f, len, needs_quote);
    }
    out[pos] = '\0';
    return nc_str_own(out);
}

static inline bool nc_toml_is_bare_key(nc_str key, size_t len) {
    if (!key || len == 0U) return false;
    for (size_t i = 0U; i < len; i++) {
        unsigned char c = (unsigned char)key[i];
        bool ok = (c >= 'A' && c <= 'Z') ||
                  (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') ||
                  c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

static inline nc_str nc_raw_toml_encode_kv(nc_str key, nc_str val) {
    static const char hex[] = "0123456789abcdef";
    const size_t max_b = (size_t)NC_MAX_PARSE_BYTES;
    if (!key) return NULL;
    size_t klen = 0U;
    if (!nc_check_max_bytes(key, max_b, &klen)) return NULL;
    if (!nc_toml_is_bare_key(key, klen)) return NULL;
    if (klen > max_b - 5U) return NULL; /* " = \"" ... "\"" */
    size_t total = klen + 5U;
    const unsigned char* s = (const unsigned char*)(val ? val : "");
    for (const unsigned char* p = s; *p; p++) {
        size_t add = 1U;
        if (*p == '\\' || *p == '"' || *p == '\n' || *p == '\r' || *p == '\t' || *p == '\b' || *p == '\f') add = 2U;
        else if (*p < 0x20U || *p == 0x7FU) add = 6U;
        if (add > max_b - total) return NULL;
        total += add;
    }
    char* out = (char*)malloc(total + 1U);
    if (!out) nc_oom();
    size_t j = 0U;
    memcpy(out + j, key, klen);
    j += klen;
    out[j++] = ' ';
    out[j++] = '=';
    out[j++] = ' ';
    out[j++] = '"';
    for (const unsigned char* p = s; *p; p++) {
        switch (*p) {
            case '\\': out[j++] = '\\'; out[j++] = '\\'; break;
            case '"':  out[j++] = '\\'; out[j++] = '"';  break;
            case '\n': out[j++] = '\\'; out[j++] = 'n';  break;
            case '\r': out[j++] = '\\'; out[j++] = 'r';  break;
            case '\t': out[j++] = '\\'; out[j++] = 't';  break;
            case '\b': out[j++] = '\\'; out[j++] = 'b';  break;
            case '\f': out[j++] = '\\'; out[j++] = 'f';  break;
            default:
                if (*p < 0x20U || *p == 0x7FU) {
                    out[j++] = '\\'; out[j++] = 'u';
                    out[j++] = '0'; out[j++] = '0';
                    out[j++] = hex[(*p >> 4U) & 0x0FU];
                    out[j++] = hex[*p & 0x0FU];
                } else {
                    out[j++] = (char)*p;
                }
                break;
        }
    }
    out[j++] = '"';
    out[j] = '\0';
    return nc_str_own(out);
}

static inline nc_str nc_str_format_i64(nc_str prefix, int64_t n, nc_str suffix) {
    const char* pre = prefix ? prefix : "";
    const char* suf = suffix ? suffix : "";
    char numbuf[32];
    int n_written = snprintf(numbuf, sizeof(numbuf), "%lld", (long long)n);
    size_t nlen = (n_written > 0 && (size_t)n_written < sizeof(numbuf)) ? (size_t)n_written : 0U;
    size_t plen = strlen(pre);
    size_t slen = strlen(suf);
    if (plen > SIZE_MAX - 1U - nlen || slen > SIZE_MAX - 1U - nlen - plen) nc_oom();
    char* out = (char*)malloc(plen + nlen + slen + 1U);
    if (!out) nc_oom();
    if (plen > 0U) memcpy(out, pre, plen);
    if (nlen > 0U) memcpy(out + plen, numbuf, nlen);
    if (slen > 0U) memcpy(out + plen + nlen, suf, slen);
    out[plen + nlen + slen] = '\0';
    return nc_str_own(out);
}

#if !defined(NC_RT_SLIM) || defined(NC_RT_NEED_REGEX_TIME_V24)
static inline nc_str nc_time_format_tz(int64_t epoch_s, int64_t offset_minutes) {
    if (offset_minutes < -1439 || offset_minutes > 1439) return "";
    int64_t adj = epoch_s + offset_minutes * 60LL;
    int64_t days = nc_floor_div_i64(adj, 86400LL);
    int64_t rem = adj - days * 86400LL;
    int64_t y = 0;
    unsigned mo = 0U, da = 0U;
    nc_civil_from_days(days, &y, &mo, &da);
    unsigned hh = (unsigned)(rem / 3600LL);
    unsigned mi = (unsigned)((rem / 60LL) % 60LL);
    unsigned ss = (unsigned)(rem % 60LL);
    char* out = (char*)nc_arena_track(malloc(40U));
    if (!out) nc_oom();
    size_t j = 0U;
    if (y >= 0 && y <= 9999) {
        nc_write_4d(out + j, (unsigned)y);
        j += 4U;
    } else {
        int w = snprintf(out + j, 40U - j, "%lld", (long long)y);
        if (w > 0) j += (size_t)w;
    }
    out[j++] = '-'; nc_write_2d(out + j, mo); j += 2U;
    out[j++] = '-'; nc_write_2d(out + j, da); j += 2U;
    out[j++] = 'T'; nc_write_2d(out + j, hh); j += 2U;
    out[j++] = ':'; nc_write_2d(out + j, mi); j += 2U;
    out[j++] = ':'; nc_write_2d(out + j, ss); j += 2U;
    if (offset_minutes == 0) {
        out[j++] = 'Z';
    } else {
        int64_t abs_off = offset_minutes < 0 ? -offset_minutes : offset_minutes;
        out[j++] = offset_minutes < 0 ? '-' : '+';
        nc_write_2d(out + j, (unsigned)(abs_off / 60LL)); j += 2U;
        out[j++] = ':';
        nc_write_2d(out + j, (unsigned)(abs_off % 60LL)); j += 2U;
    }
    out[j] = '\0';
    return out;
}
#endif /* NC_RT_NEED_REGEX_TIME_V24 */

static inline unsigned char nc_http_ascii_lower(unsigned char c) {
    return (c >= 'A' && c <= 'Z') ? (unsigned char)(c + ('a' - 'A')) : c;
}

static inline bool nc_http_is_hex_digit(unsigned char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

static inline bool nc_http_path_has_traversal(const char* path) {
    if (!path) return true;
    const char* s = path;
    while (*s && *s != '?' && *s != '#') {
        if (*s == '/') {
            s++;
            continue;
        }
        const char* seg_start = s;
        while (*s && *s != '/' && *s != '?' && *s != '#') {
            unsigned char c = (unsigned char)*s;
            if (c == '\\') return true;
            if (c == '%' && s[1] != '\0' && s[2] != '\0') {
                unsigned char h1 = nc_http_ascii_lower((unsigned char)s[1]);
                unsigned char h2 = nc_http_ascii_lower((unsigned char)s[2]);
                if ((h1 == '2' && (h2 == 'e' || h2 == 'f')) ||
                    (h1 == '5' && h2 == 'c') ||
                    (h1 == '0' && h2 == '0')) {
                    return true;
                }
                if (h1 == '2' && h2 == '5' &&
                    s[3] != '\0' && s[4] != '\0' &&
                    nc_http_is_hex_digit((unsigned char)s[3]) &&
                    nc_http_is_hex_digit((unsigned char)s[4])) {
                    return true;
                }
            }
            s++;
        }
        size_t seg_len = (size_t)(s - seg_start);
        if ((seg_len == 1U && seg_start[0] == '.') ||
            (seg_len == 2U && seg_start[0] == '.' && seg_start[1] == '.')) {
            return true;
        }
    }
    return false;
}

static inline bool nc_http_route_match_impl(nc_str pattern, nc_str path, nc_str param_name, nc_str* out_param) {
    if (out_param) *out_param = NULL;
    if (!pattern || !path) return false;
    if (nc_http_path_has_traversal(path)) return false;
    size_t want_len = param_name ? strlen(param_name) : 0U;
    const char* found_start = NULL;
    size_t found_len = 0U;
    const char* p = pattern;
    const char* s = path;
    while (*p == '/') p++;
    while (*s == '/') s++;
    for (;;) {
        const char* p_end = p;
        while (*p_end && *p_end != '/') p_end++;
        size_t plen = (size_t)(p_end - p);
        const char* s_end = s;
        while (*s_end && *s_end != '/' && *s_end != '?' && *s_end != '#') s_end++;
        size_t slen = (size_t)(s_end - s);
        if (plen == 1U && p[0] == '*') {
            if (out_param && found_start) {
                char* out = (char*)nc_arena_track(malloc(found_len + 1U));
                if (!out) nc_oom();
                if (found_len > 0U) memcpy(out, found_start, found_len);
                out[found_len] = '\0';
                *out_param = out;
            }
            return true;
        }
        if (plen == 0U && slen == 0U) {
            if (out_param && found_start) {
                char* out = (char*)nc_arena_track(malloc(found_len + 1U));
                if (!out) nc_oom();
                if (found_len > 0U) memcpy(out, found_start, found_len);
                out[found_len] = '\0';
                *out_param = out;
            }
            return true;
        }
        if (plen == 0U || slen == 0U) {
            return false;
        }
        if (p[0] == ':') {
            if (out_param && param_name && plen > 1U && (plen - 1U) == want_len && memcmp(p + 1, param_name, want_len) == 0) {
                found_start = s;
                found_len = slen;
            }
        } else {
            if (plen != slen || memcmp(p, s, plen) != 0) return false;
        }
        p = (*p_end == '/') ? p_end + 1 : p_end;
        s = (*s_end == '/') ? s_end + 1 : s_end;
        if (*s == '?' || *s == '#') {
            while (*s) s++;
        }
        if (*p == '\0' && *s == '\0') {
            if (out_param && found_start) {
                char* out = (char*)nc_arena_track(malloc(found_len + 1U));
                if (!out) nc_oom();
                if (found_len > 0U) memcpy(out, found_start, found_len);
                out[found_len] = '\0';
                *out_param = out;
            }
            return true;
        }
    }
}

static inline bool nc_http_route_match(nc_str pattern, nc_str path) {
    return nc_http_route_match_impl(pattern, path, NULL, NULL);
}

static inline nc_str nc_raw_http_route_param(nc_str pattern, nc_str path, nc_str name) {
    if (!pattern || !path || !name || name[0] == '\0') return NULL;
    nc_str val = NULL;
    if (!nc_http_route_match_impl(pattern, path, name, &val)) return NULL;
    return val;
}

static inline uint32_t nc_sha1_rotl(uint32_t x, unsigned n) {
    return (x << n) | (x >> (32U - n));
}

static inline void nc_sha1(const uint8_t* msg, size_t len, uint8_t out[20]) {
    uint32_t h0 = 0x67452301U, h1 = 0xEFCDAB89U, h2 = 0x98BADCFEU, h3 = 0x10325476U, h4 = 0xC3D2E1F0U;
    size_t padded_len = ((len + 9U + 63U) / 64U) * 64U;
    uint8_t* buf = (uint8_t*)calloc(padded_len, 1U);
    if (!buf) nc_oom();
    if (len > 0U) memcpy(buf, msg, len);
    buf[len] = 0x80U;
    uint64_t bit_len = (uint64_t)len * 8ULL;
    for (int i = 0; i < 8; i++) {
        buf[padded_len - 1U - (size_t)i] = (uint8_t)(bit_len >> (unsigned)(i * 8));
    }
    for (size_t off = 0U; off < padded_len; off += 64U) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++) {
            size_t k = off + (size_t)i * 4U;
            w[i] = ((uint32_t)buf[k] << 24U) | ((uint32_t)buf[k + 1U] << 16U)
                 | ((uint32_t)buf[k + 2U] << 8U) | (uint32_t)buf[k + 3U];
        }
        for (int i = 16; i < 80; i++) {
            w[i] = nc_sha1_rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1U);
        }
        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20)      { f = (b & c) | ((~b) & d);           k = 0x5A827999U; }
            else if (i < 40) { f = b ^ c ^ d;                      k = 0x6ED9EBA1U; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d);    k = 0x8F1BBCDCU; }
            else             { f = b ^ c ^ d;                      k = 0xCA62C1D6U; }
            uint32_t tmp = nc_sha1_rotl(a, 5U) + f + e + k + w[i];
            e = d; d = c; c = nc_sha1_rotl(b, 30U); b = a; a = tmp;
        }
        h0 += a; h1 += b; h2 += c; h3 += d; h4 += e;
    }
    free(buf);
    uint32_t hs[5] = { h0, h1, h2, h3, h4 };
    for (int i = 0; i < 5; i++) {
        out[i * 4 + 0] = (uint8_t)(hs[i] >> 24U);
        out[i * 4 + 1] = (uint8_t)(hs[i] >> 16U);
        out[i * 4 + 2] = (uint8_t)(hs[i] >> 8U);
        out[i * 4 + 3] = (uint8_t)(hs[i]);
    }
}

static inline nc_str nc_ws_accept_key(nc_str client_key) {
    static const char guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (!client_key || client_key[0] == '\0') {
        char* empty = (char*)nc_arena_track(malloc(1U));
        if (!empty) nc_oom();
        empty[0] = '\0';
        return empty;
    }
    size_t klen = strlen(client_key);
    if (klen > 256U) {
        char* empty = (char*)nc_arena_track(malloc(1U));
        if (!empty) nc_oom();
        empty[0] = '\0';
        return empty;
    }
    for (size_t i = 0U; i < klen; i++) {
        unsigned char c = (unsigned char)client_key[i];
        if (c < 0x20U || c == 0x7FU) {
            char* empty = (char*)nc_arena_track(malloc(1U));
            if (!empty) nc_oom();
            empty[0] = '\0';
            return empty;
        }
    }
    const char* key = client_key;
    size_t glen = sizeof(guid) - 1U;
    uint8_t* combined = (uint8_t*)malloc(klen + glen);
    if (!combined) nc_oom();
    if (klen > 0U) memcpy(combined, key, klen);
    memcpy(combined + klen, guid, glen);
    uint8_t digest[20];
    nc_sha1(combined, klen + glen, digest);
    free(combined);
    char* out = (char*)nc_arena_track(malloc(32U));
    if (!out) nc_oom();
    size_t j = 0U;
    for (size_t i = 0U; i < 20U; i += 3U) {
        uint32_t v = ((uint32_t)digest[i]) << 16U;
        if (i + 1U < 20U) v |= ((uint32_t)digest[i + 1U]) << 8U;
        if (i + 2U < 20U) v |= (uint32_t)digest[i + 2U];
        out[j++] = b64[(v >> 18U) & 0x3FU];
        out[j++] = b64[(v >> 12U) & 0x3FU];
        out[j++] = (i + 1U < 20U) ? b64[(v >> 6U) & 0x3FU] : '=';
        out[j++] = (i + 2U < 20U) ? b64[v & 0x3FU] : '=';
    }
    out[j] = '\0';
    return out;
}

static inline nc_str nc_ws_encode_text_frame(nc_str payload) {
    static const char hex[] = "0123456789abcdef";
    const char* p = payload ? payload : "";
    size_t plen = strlen(p);
    if (plen > 65535U) {
        char* empty = (char*)nc_arena_track(malloc(1U));
        if (!empty) nc_oom();
        empty[0] = '\0';
        return empty;
    }
    size_t hlen = (plen <= 125U) ? 2U : 4U;
    size_t flen = hlen + plen;
    char* out = (char*)nc_arena_track(malloc(flen * 2U + 1U));
    if (!out) nc_oom();
    size_t pos = 0U;
    uint8_t b0 = 0x81U;
    out[pos++] = hex[(b0 >> 4U) & 0x0FU];
    out[pos++] = hex[b0 & 0x0FU];
    if (plen <= 125U) {
        uint8_t b1 = (uint8_t)plen;
        out[pos++] = hex[(b1 >> 4U) & 0x0FU];
        out[pos++] = hex[b1 & 0x0FU];
    } else {
        uint8_t b1 = 126U;
        uint8_t b2 = (uint8_t)((plen >> 8U) & 0xFFU);
        uint8_t b3 = (uint8_t)(plen & 0xFFU);
        out[pos++] = hex[(b1 >> 4U) & 0x0FU];
        out[pos++] = hex[b1 & 0x0FU];
        out[pos++] = hex[(b2 >> 4U) & 0x0FU];
        out[pos++] = hex[b2 & 0x0FU];
        out[pos++] = hex[(b3 >> 4U) & 0x0FU];
        out[pos++] = hex[b3 & 0x0FU];
    }
    for (size_t i = 0U; i < plen; i++) {
        uint8_t b = (uint8_t)p[i];
        out[pos++] = hex[(b >> 4U) & 0x0FU];
        out[pos++] = hex[b & 0x0FU];
    }
    out[pos] = '\0';
    return out;
}

#if !defined(NC_RT_SLIM) || (defined(NC_RT_NEED_CRYPTO) && defined(NC_RT_NEED_REGEX_TIME_V24))
static inline nc_str nc_raw_ws_decode_frame(nc_str frame_hex) {
    if (!frame_hex) return NULL;
    uint8_t* raw = NULL;
    size_t raw_len = 0U;
    if (!nc_hex_decode(frame_hex, &raw, &raw_len)) return NULL;
    if (raw_len < 2U) {
        free(raw);
        return NULL;
    }
    if ((raw[0] & 0x70U) != 0U) {
        free(raw);
        return NULL;
    }
    uint8_t opcode = (uint8_t)(raw[0] & 0x0FU);
    if ((opcode >= 3U && opcode <= 7U) || opcode >= 11U) {
        free(raw);
        return NULL;
    }
    bool masked = (raw[1] & 0x80U) != 0U;
    size_t plen = (size_t)(raw[1] & 0x7FU);
    if (opcode >= 8U && plen > 125U) {
        free(raw);
        return NULL;
    }
    size_t off = 2U;
    if (plen == 126U) {
        if (raw_len < 4U) {
            free(raw);
            return NULL;
        }
        plen = ((size_t)raw[2] << 8U) | (size_t)raw[3];
        off = 4U;
    } else if (plen == 127U) {
        free(raw);
        return NULL;
    }
    uint8_t mask[4] = { 0U, 0U, 0U, 0U };
    if (masked) {
        if (raw_len < off + 4U) {
            free(raw);
            return NULL;
        }
        mask[0] = raw[off];
        mask[1] = raw[off + 1U];
        mask[2] = raw[off + 2U];
        mask[3] = raw[off + 3U];
        off += 4U;
    }
    if (raw_len < off + plen) {
        free(raw);
        return NULL;
    }
    char* out = (char*)malloc(plen + 1U);
    if (!out) {
        free(raw);
        nc_oom();
    }
    for (size_t i = 0U; i < plen; i++) {
        uint8_t b = raw[off + i];
        if (masked) b = (uint8_t)(b ^ mask[i & 3U]);
        out[i] = (char)b;
    }
    out[plen] = '\0';
    free(raw);
    if (opcode == 1U) {
        size_t pos = 0U;
        while (pos < plen) {
            if ((unsigned char)out[pos] == 0x00U) {
                free(out);
                return NULL;
            }
            uint32_t cp = 0U;
            size_t adv = 0U;
            if (!nc_utf8_decode_strict((const unsigned char*)out + pos, plen - pos, &cp, &adv) || adv == 0U) {
                free(out);
                return NULL;
            }
            pos += adv;
        }
    }
    return (nc_str)nc_arena_track(out);
}
#endif /* NC_RT_NEED_CRYPTO && NC_RT_NEED_REGEX_TIME_V24 */

#endif /* NC_RT_NEED_STDLIB_V26 */
/* === NC_RT_SEC:STDLIB_V26_END === */



#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#endif /* NC_RT_H */


#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wparentheses-equality"
#endif
typedef struct { uint8_t data[1184]; } nc_bytes_1184;
static inline uint8_t nc_bytes_1184_at(nc_bytes_1184 value, int64_t index) {
return nc_bytes_at(value.data, 1184, index);
}
static inline bool nc_bytes_1184_eq(nc_bytes_1184 a, nc_bytes_1184 b) {
return nc_bytes_eq(a.data, b.data, 1184);
}
typedef struct { uint8_t data[2400]; } nc_bytes_2400;
static inline uint8_t nc_bytes_2400_at(nc_bytes_2400 value, int64_t index) {
return nc_bytes_at(value.data, 2400, index);
}
static inline bool nc_bytes_2400_eq(nc_bytes_2400 a, nc_bytes_2400 b) {
return nc_bytes_eq(a.data, b.data, 2400);
}
typedef struct { nc_bytes_2400 value; } nc_secret_bytes_2400;
static inline bool nc_secret_bytes_2400_eq(nc_secret_bytes_2400 a, nc_secret_bytes_2400 b) {
return nc_ct_eq_mem(&a.value, &b.value, sizeof(a.value));
}
typedef struct { uint8_t data[1088]; } nc_bytes_1088;
static inline uint8_t nc_bytes_1088_at(nc_bytes_1088 value, int64_t index) {
return nc_bytes_at(value.data, 1088, index);
}
static inline bool nc_bytes_1088_eq(nc_bytes_1088 a, nc_bytes_1088 b) {
return nc_bytes_eq(a.data, b.data, 1088);
}
typedef struct { uint8_t data[32]; } nc_bytes_32;
static inline uint8_t nc_bytes_32_at(nc_bytes_32 value, int64_t index) {
return nc_bytes_at(value.data, 32, index);
}
static inline bool nc_bytes_32_eq(nc_bytes_32 a, nc_bytes_32 b) {
return nc_bytes_eq(a.data, b.data, 32);
}
typedef struct { nc_bytes_32 value; } nc_secret_bytes_32;
static inline bool nc_secret_bytes_32_eq(nc_secret_bytes_32 a, nc_secret_bytes_32 b) {
return nc_ct_eq_mem(&a.value, &b.value, sizeof(a.value));
}
typedef struct { uint8_t data[1216]; } nc_bytes_1216;
static inline uint8_t nc_bytes_1216_at(nc_bytes_1216 value, int64_t index) {
return nc_bytes_at(value.data, 1216, index);
}
static inline bool nc_bytes_1216_eq(nc_bytes_1216 a, nc_bytes_1216 b) {
return nc_bytes_eq(a.data, b.data, 1216);
}
typedef struct { uint8_t data[1120]; } nc_bytes_1120;
static inline uint8_t nc_bytes_1120_at(nc_bytes_1120 value, int64_t index) {
return nc_bytes_at(value.data, 1120, index);
}
static inline bool nc_bytes_1120_eq(nc_bytes_1120 a, nc_bytes_1120 b) {
return nc_bytes_eq(a.data, b.data, 1120);
}
typedef struct { uint8_t data[1952]; } nc_bytes_1952;
static inline uint8_t nc_bytes_1952_at(nc_bytes_1952 value, int64_t index) {
return nc_bytes_at(value.data, 1952, index);
}
static inline bool nc_bytes_1952_eq(nc_bytes_1952 a, nc_bytes_1952 b) {
return nc_bytes_eq(a.data, b.data, 1952);
}
typedef struct { uint8_t data[4032]; } nc_bytes_4032;
static inline uint8_t nc_bytes_4032_at(nc_bytes_4032 value, int64_t index) {
return nc_bytes_at(value.data, 4032, index);
}
static inline bool nc_bytes_4032_eq(nc_bytes_4032 a, nc_bytes_4032 b) {
return nc_bytes_eq(a.data, b.data, 4032);
}
typedef struct { nc_bytes_4032 value; } nc_secret_bytes_4032;
static inline bool nc_secret_bytes_4032_eq(nc_secret_bytes_4032 a, nc_secret_bytes_4032 b) {
return nc_ct_eq_mem(&a.value, &b.value, sizeof(a.value));
}
typedef struct { uint8_t data[1984]; } nc_bytes_1984;
static inline uint8_t nc_bytes_1984_at(nc_bytes_1984 value, int64_t index) {
return nc_bytes_at(value.data, 1984, index);
}
static inline bool nc_bytes_1984_eq(nc_bytes_1984 a, nc_bytes_1984 b) {
return nc_bytes_eq(a.data, b.data, 1984);
}
typedef struct { uint8_t data[4064]; } nc_bytes_4064;
static inline uint8_t nc_bytes_4064_at(nc_bytes_4064 value, int64_t index) {
return nc_bytes_at(value.data, 4064, index);
}
static inline bool nc_bytes_4064_eq(nc_bytes_4064 a, nc_bytes_4064 b) {
return nc_bytes_eq(a.data, b.data, 4064);
}
typedef struct { nc_bytes_4064 value; } nc_secret_bytes_4064;
static inline bool nc_secret_bytes_4064_eq(nc_secret_bytes_4064 a, nc_secret_bytes_4064 b) {
return nc_ct_eq_mem(&a.value, &b.value, sizeof(a.value));
}
NC_DEFINE_OPT(nc_opt_i64, int64_t)
NC_DEFINE_VEC(nc_vec_i64, int64_t, nc_opt_i64, NC_NOOP_RC, NC_NOOP_RC)
NC_DEFINE_VEC_SORT_BY(nc_vec_i64, int64_t)
NC_DEFINE_VEC_SORT(nc_vec_i64, int64_t, NC_LESS_INT)
NC_DEFINE_RES(nc_res_secret_bytes_32_str, nc_secret_bytes_32, nc_str)
NC_DEFINE_RES_RC_DECL(nc_res_secret_bytes_32_str)
typedef struct { uint8_t data[3309]; } nc_bytes_3309;
static inline uint8_t nc_bytes_3309_at(nc_bytes_3309 value, int64_t index) {
return nc_bytes_at(value.data, 3309, index);
}
static inline bool nc_bytes_3309_eq(nc_bytes_3309 a, nc_bytes_3309 b) {
return nc_bytes_eq(a.data, b.data, 3309);
}
NC_DEFINE_RES(nc_res_bytes_3309_str, nc_bytes_3309, nc_str)
NC_DEFINE_RES_RC_DECL(nc_res_bytes_3309_str)
typedef struct { uint8_t data[3381]; } nc_bytes_3381;
static inline uint8_t nc_bytes_3381_at(nc_bytes_3381 value, int64_t index) {
return nc_bytes_at(value.data, 3381, index);
}
static inline bool nc_bytes_3381_eq(nc_bytes_3381 a, nc_bytes_3381 b) {
return nc_bytes_eq(a.data, b.data, 3381);
}
NC_DEFINE_RES(nc_res_bytes_3381_str, nc_bytes_3381, nc_str)
NC_DEFINE_RES_RC_DECL(nc_res_bytes_3381_str)

typedef struct {
    nc_bytes_1184 public_key;
    nc_secret_bytes_2400 private_key;
} nc_struct_MlKem768KeyPair;

typedef struct {
    nc_bytes_1088 ciphertext;
    nc_secret_bytes_32 shared_secret;
} nc_struct_MlKem768Encapsulation;

typedef struct {
    nc_bytes_1216 public_key;
    nc_secret_bytes_32 private_key;
} nc_struct_XWingKeyPair;

typedef struct {
    nc_bytes_1120 ciphertext;
    nc_secret_bytes_32 shared_secret;
} nc_struct_XWingEncapsulation;

typedef struct {
    nc_bytes_1952 public_key;
    nc_secret_bytes_4032 private_key;
} nc_struct_MlDsa65KeyPair;

typedef struct {
    nc_bytes_1984 public_key;
    nc_secret_bytes_4064 private_key;
} nc_struct_HybridSigKeyPair;

typedef struct {
    nc_vec_i64 px;
    nc_vec_i64 py;
    nc_vec_i64 vx;
    nc_vec_i64 vy;
    nc_vec_i64 mass;
    nc_vec_i64 energy;
} nc_struct_SimState;
static inline nc_struct_SimState nc_struct_SimState_inc(nc_struct_SimState s);
static inline void nc_struct_SimState_dec(nc_struct_SimState s);

typedef struct {
    nc_vec_i64 fb;
    int64_t hash;
} nc_struct_FrameOut;
static inline nc_struct_FrameOut nc_struct_FrameOut_inc(nc_struct_FrameOut s);
static inline void nc_struct_FrameOut_dec(nc_struct_FrameOut s);

NC_DEFINE_RES(nc_res_MlKem768Encapsulation_str, nc_struct_MlKem768Encapsulation, nc_str)
NC_DEFINE_RES_RC_DECL(nc_res_MlKem768Encapsulation_str)
NC_DEFINE_RES(nc_res_XWingEncapsulation_str, nc_struct_XWingEncapsulation, nc_str)
NC_DEFINE_RES_RC_DECL(nc_res_XWingEncapsulation_str)

NC_DEFINE_RES_RC(nc_res_secret_bytes_32_str, NC_NOOP_RC, NC_NOOP_RC, nc_str_inc, nc_str_dec)
NC_DEFINE_RES_RC(nc_res_bytes_3309_str, NC_NOOP_RC, NC_NOOP_RC, nc_str_inc, nc_str_dec)
NC_DEFINE_RES_RC(nc_res_bytes_3381_str, NC_NOOP_RC, NC_NOOP_RC, nc_str_inc, nc_str_dec)
NC_DEFINE_RES_RC(nc_res_MlKem768Encapsulation_str, NC_NOOP_RC, NC_NOOP_RC, nc_str_inc, nc_str_dec)
NC_DEFINE_RES_RC(nc_res_XWingEncapsulation_str, NC_NOOP_RC, NC_NOOP_RC, nc_str_inc, nc_str_dec)

static inline nc_struct_SimState nc_struct_SimState_inc(nc_struct_SimState s);
static inline void nc_struct_SimState_dec(nc_struct_SimState s);
static inline nc_struct_FrameOut nc_struct_FrameOut_inc(nc_struct_FrameOut s);
static inline void nc_struct_FrameOut_dec(nc_struct_FrameOut s);
static inline nc_struct_SimState nc_struct_SimState_inc(nc_struct_SimState s) {
    nc_vec_i64_inc(s.px);
    nc_vec_i64_inc(s.py);
    nc_vec_i64_inc(s.vx);
    nc_vec_i64_inc(s.vy);
    nc_vec_i64_inc(s.mass);
    nc_vec_i64_inc(s.energy);
    return s;
}
static inline void nc_struct_SimState_dec(nc_struct_SimState s) {
    nc_vec_i64_dec(s.px);
    nc_vec_i64_dec(s.py);
    nc_vec_i64_dec(s.vx);
    nc_vec_i64_dec(s.vy);
    nc_vec_i64_dec(s.mass);
    nc_vec_i64_dec(s.energy);
}
static inline nc_struct_FrameOut nc_struct_FrameOut_inc(nc_struct_FrameOut s) {
    nc_vec_i64_inc(s.fb);
    return s;
}
static inline void nc_struct_FrameOut_dec(nc_struct_FrameOut s) {
    nc_vec_i64_dec(s.fb);
}

static inline nc_opt_i64 nc_stdlib_json_get_i64(nc_str json, nc_str key) { int64_t v = 0; return nc_raw_json_get_i64(json, key, &v) ? nc_opt_i64_some(v) : nc_opt_i64_none(); }
static inline nc_opt_i64 nc_stdlib_json_array_len(nc_str json) { int64_t v = 0; return nc_raw_json_array_len(json, &v) ? nc_opt_i64_some(v) : nc_opt_i64_none(); }

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#endif /* NC_SHARED_H */
