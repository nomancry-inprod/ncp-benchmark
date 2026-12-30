#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *key;
    int64_t val;
    int used;
} Slot;

static uint64_t fnv1a(const char *s) {
    uint64_t h = 14695981039346656037ULL;
    while (*s) {
        h ^= (unsigned char)*s++;
        h *= 1099511628211ULL;
    }
    return h;
}

typedef struct {
    Slot *slots;
    size_t cap;
    size_t len;
} Map;

static void map_init(Map *m, size_t cap) {
    m->slots = (Slot *)calloc(cap, sizeof(Slot));
    m->cap = cap;
    m->len = 0;
}

static void map_grow(Map *m) {
    size_t new_cap = m->cap * 2;
    Slot *ns = (Slot *)calloc(new_cap, sizeof(Slot));
    for (size_t i = 0; i < m->cap; i++) {
        if (!m->slots[i].used) continue;
        size_t idx = (size_t)(fnv1a(m->slots[i].key) & (new_cap - 1));
        while (ns[idx].used) idx = (idx + 1) & (new_cap - 1);
        ns[idx] = m->slots[i];
    }
    free(m->slots);
    m->slots = ns;
    m->cap = new_cap;
}

static int64_t map_get(const Map *m, const char *key) {
    size_t idx = (size_t)(fnv1a(key) & (m->cap - 1));
    while (m->slots[idx].used) {
        if (strcmp(m->slots[idx].key, key) == 0) return m->slots[idx].val;
        idx = (idx + 1) & (m->cap - 1);
    }
    return 0;
}

static void map_set(Map *m, const char *key, int64_t val) {
    if ((m->len + 1) * 10 >= m->cap * 7) map_grow(m);
    size_t idx = (size_t)(fnv1a(key) & (m->cap - 1));
    while (m->slots[idx].used) {
        if (strcmp(m->slots[idx].key, key) == 0) {
            m->slots[idx].val = val;
            return;
        }
        idx = (idx + 1) & (m->cap - 1);
    }
    size_t n = strlen(key) + 1;
    char *cp = (char *)malloc(n);
    memcpy(cp, key, n);
    m->slots[idx].key = cp;
    m->slots[idx].val = val;
    m->slots[idx].used = 1;
    m->len++;
}

int main(void) {
    Map m;
    map_init(&m, 64);
    char buf[32];
    for (int64_t i = 0; i < 100000; i++) {
        snprintf(buf, sizeof(buf), "k%" PRId64, i % 20000);
        int64_t prev = map_get(&m, buf);
        map_set(&m, buf, prev + (i % 97) + 1);
    }
    int64_t total = 0;
    for (int r = 0; r < 5; r++) {
        for (int64_t j = 0; j < 20000; j++) {
            snprintf(buf, sizeof(buf), "k%" PRId64, j);
            total += map_get(&m, buf);
        }
    }
    printf("%" PRId64 "\n", total);
    for (size_t i = 0; i < m.cap; i++) free(m.slots[i].key);
    free(m.slots);
    return 0;
}
