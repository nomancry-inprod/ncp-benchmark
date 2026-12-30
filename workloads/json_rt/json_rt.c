#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int64_t id;
    int64_t score;
    bool active;
    char tag[32];
} Item;

static int parse_item(const char *s, Item *out) {
    const char *p = strstr(s, "\"id\":");
    if (!p) return -1;
    out->id = strtoll(p + 5, NULL, 10);
    p = strstr(s, "\"score\":");
    if (!p) return -1;
    out->score = strtoll(p + 8, NULL, 10);
    p = strstr(s, "\"active\":");
    if (!p) return -1;
    out->active = (strncmp(p + 9, "true", 4) == 0);
    p = strstr(s, "\"tag\":\"");
    if (!p) return -1;
    p += 7;
    const char *end = strchr(p, '"');
    if (!end) return -1;
    size_t n = (size_t)(end - p);
    if (n >= sizeof(out->tag)) n = sizeof(out->tag) - 1;
    memcpy(out->tag, p, n);
    out->tag[n] = '\0';
    return 0;
}

int main(void) {
    int64_t total = 0;
    char buf[128];
    for (int64_t i = 0; i < 20000; i++) {
        int64_t score = (i * 37) % 10000;
        bool active = (i % 2) == 0;
        snprintf(buf, sizeof(buf),
                 "{\"id\":%" PRId64 ",\"score\":%" PRId64 ",\"active\":%s,\"tag\":\"item\"}",
                 i, score, active ? "true" : "false");
        Item dec;
        if (parse_item(buf, &dec) == 0) {
            total += dec.id + dec.score + (dec.active ? 1 : 0) + (int64_t)strlen(dec.tag);
        }
    }
    printf("%" PRId64 "\n", total);
    return 0;
}
