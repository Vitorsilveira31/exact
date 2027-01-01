// Check the shared package framing against serde-produced Rust header fixtures.
#include "../compiler/selection/dev-desktop-package.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *allocate(size_t size) {
    return malloc(size);
}

static int nibble(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}

static bool check_line(char *line) {
    char *expected_digest = line;
    char *digest_text = strchr(line, ' ');
    if (!digest_text) {
        fprintf(stderr, "fixture row has no digest separator\n");
        return false;
    }
    *digest_text++ = '\0';
    char *header = digest_text;
    size_t digest_length = (size_t)(digest_text - expected_digest - 1);
    if (digest_length != 64) {
        fprintf(stderr, "fixture digest has %zu characters\n", digest_length);
        return false;
    }
    uint8_t expected[32];
    for (size_t i = 0; i < sizeof expected; i++) {
        int high = nibble(expected_digest[i * 2]), low = nibble(expected_digest[i * 2 + 1]);
        if (high < 0 || low < 0) {
            fprintf(stderr, "fixture digest is not lowercase hexadecimal\n");
            return false;
        }
        expected[i] = (uint8_t)(high * 16 + low);
    }
    struct slice payload = TEXT("plan");
    struct slice_list chunks = {.at = &payload, .count = 1, .room = 1};
    struct u8_list bytes = {};
    struct slice error = {};
    if (!dev_desktop_package_encode((struct slice){header, (uint32_t)strlen(header)},
                                    chunks, &bytes, &error)) {
        fprintf(stderr, "package encode failed\n");
        return false;
    }
    size_t body_length = strlen(header) + 1 + payload.length;
    bool matches = bytes.count == body_length + sizeof expected
                   && memcmp(bytes.at, expected, sizeof expected) == 0
                   && memcmp(bytes.at + sizeof expected, header, strlen(header)) == 0
                   && bytes.at[sizeof expected + strlen(header)] == '\n'
                   && memcmp(bytes.at + sizeof expected + strlen(header) + 1, payload.at,
                             payload.length) == 0;
    if (!matches)
        fprintf(stderr, "Rust package fixture mismatch: %s\n", line);
    return matches;
}

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    FILE *fixture = fopen(argv[1], "r");
    if (!fixture)
        return 2;
    char line[4096];
    unsigned checked = 0;
    while (fgets(line, sizeof line, fixture)) {
        if (line[0] == '#' || line[0] == '\n')
            continue;
        size_t length = strcspn(line, "\r\n");
        line[length] = '\0';
        char *kind = strchr(line, ' ');
        if (!kind) {
            fprintf(stderr, "fixture row has no kind separator\n");
            return 1;
        }
        *kind = '\0';
        if (!check_line(kind + 1))
            return 1;
        checked++;
    }
    fclose(fixture);
    if (checked != 2)
        fprintf(stderr, "expected two Rust package fixtures, got %u\n", checked);
    return checked == 2 ? 0 : 1;
}
