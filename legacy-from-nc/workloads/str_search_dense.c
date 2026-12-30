#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    size_t cap = 256, len = 0, hits = 0;
    char *s = (char *)malloc(cap);
    if (!s) return 1;
    s[0] = '\0';
    for (int i = 0; i < 20000; i++) {
        if (len + 9 > cap) {
            cap *= 2;
            char *grown = (char *)realloc(s, cap);
            if (!grown) return 1;
            s = grown;
        }
        memcpy(s + len, "abgdefgh", 9);
        len += 8;
    }
    const char *needles[4] = {"ghz", "ghx", "ghy", "ghw"};
    for (int j = 0; j < 10000; j++) {
        if (strstr(s, needles[j & 3]) != NULL) hits++;
    }
    printf("%zu\n", len + hits);
    free(s);
    return 0;
}
