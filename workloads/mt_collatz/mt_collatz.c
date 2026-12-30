#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

typedef struct {
    int64_t start;
    int64_t end_incl;
    int64_t result;
} RangeTask;

static int64_t collatz_range(int64_t start, int64_t end_incl) {
    int64_t total = 0;
    for (int64_t i = start; i <= end_incl; i++) {
        int64_t n = i;
        int64_t steps = 0;
        while (n > 1) {
            if ((n & 1) == 0) n >>= 1;
            else n = 3 * n + 1;
            steps++;
        }
        total += steps;
    }
    return total;
}

#ifdef _WIN32
static DWORD WINAPI worker_fn(LPVOID arg) {
    RangeTask *t = (RangeTask *)arg;
    t->result = collatz_range(t->start, t->end_incl);
    return 0;
}
#else
static void *worker_fn(void *arg) {
    RangeTask *t = (RangeTask *)arg;
    t->result = collatz_range(t->start, t->end_incl);
    return NULL;
}
#endif

int main(void) {
    RangeTask tasks[4] = {
        {1, 250000, 0},
        {250001, 500000, 0},
        {500001, 750000, 0},
        {750001, 1000000, 0},
    };
#ifdef _WIN32
    HANDLE threads[4];
    for (int i = 0; i < 4; i++) {
        threads[i] = CreateThread(NULL, 0, worker_fn, &tasks[i], 0, NULL);
    }
    WaitForMultipleObjects(4, threads, TRUE, INFINITE);
    for (int i = 0; i < 4; i++) CloseHandle(threads[i]);
#else
    pthread_t threads[4];
    for (int i = 0; i < 4; i++) {
        pthread_create(&threads[i], NULL, worker_fn, &tasks[i]);
    }
    for (int i = 0; i < 4; i++) pthread_join(threads[i], NULL);
#endif
    int64_t sum = tasks[0].result + tasks[1].result + tasks[2].result + tasks[3].result;
    printf("%" PRId64 "\n", sum);
    return 0;
}
