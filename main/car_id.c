#include "car_id.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_MAX_HEX 64
#define LINES_MAX    24

static int hexv(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int byte_at(const char *h) { return hexv(h[0]) << 4 | hexv(h[1]); }

/* One reply line as bare upper-case hex: the "n:" frame index of a multi-frame CAN reply and the spaces removed.
   Returns the hex length, or -1 for a line that is not hex (SEARCHING..., NO DATA, a prompt). */
static int clean_line(const char *s, size_t L, char *out)
{
    const char *colon = memchr(s, ':', L);
    size_t i = colon ? (size_t)(colon - s) + 1 : 0;
    int n = 0;
    for (; i < L; i++) {
        char c = (char)toupper((unsigned char)s[i]);
        if (isspace((unsigned char)c)) continue;
        if (hexv(c) < 0 || n >= LINE_MAX_HEX) return -1;
        out[n++] = c;
    }
    out[n] = 0;
    return n;
}

int car_id_mode09(const char *resp, uint8_t pid, uint8_t *out, size_t max)
{
    if (!resp || !out) return -1;
    char lines[LINES_MAX][LINE_MAX_HEX + 1];
    int nl = 0, total = -1;
    for (const char *p = resp; *p && nl < LINES_MAX;) {
        size_t L = strcspn(p, "\r\n");
        int n = L ? clean_line(p, L, lines[nl]) : 0;
        if (n > 0 && n <= 3 && !memchr(p, ':', L)) total = (int)strtol(lines[nl], NULL, 16);   /* "014": CAN message length */
        else if (n > 0) nl++;
        p += L;
        while (*p == '\r' || *p == '\n') p++;
    }
    char head[5];
    snprintf(head, sizeof head, "49%02X", pid);

    /* The older buses (ISO 9141-2, ISO 14230-4, J1850) answer in lines of 49 <pid> <sequence> and four data bytes */
    bool legacy = nl > 0;
    for (int i = 0; i < nl && legacy; i++)
        legacy = strlen(lines[i]) == 14 && !strncmp(lines[i], head, 4) && byte_at(lines[i] + 4) == i + 1;
    size_t n = 0;
    if (legacy) {
        for (int i = 0; i < nl; i++)
            for (int k = 0; k < 4 && n < max; k++) out[n++] = (uint8_t)byte_at(lines[i] + 6 + 2 * k);
        return (int)n;
    }

    /* ISO 15765-4: one message, 49 <pid> <item count> and the data, in up to 7-byte segments */
    char all[LINES_MAX * LINE_MAX_HEX + 1];
    size_t h = 0;
    for (int i = 0; i < nl; i++) { size_t L = strlen(lines[i]); memcpy(all + h, lines[i], L); h += L; }
    all[h] = 0;
    const char *s = strstr(all, head);
    if (!s || (size_t)(s - all) % 2) return -1;
    size_t avail = strlen(s) / 2;
    if (total > 0 && (size_t)total < avail) avail = (size_t)total;   /* drop the padding of the last segment */
    if (avail < 3) return -1;
    for (size_t i = 3; i < avail && n < max; i++) out[n++] = (uint8_t)byte_at(s + 2 * i);
    return (int)n;
}

int car_id_calid_count(const uint8_t *calid, int n)
{
    if (!calid || n <= 0 || n % 16) return 0;
    for (int b = 0; b < n; b += 16) {
        bool pad = false;
        int chars = 0;
        for (int i = b; i < b + 16; i++) {
            uint8_t c = calid[i];
            if (c == 0) { pad = true; continue; }
            if (pad || c < 0x20 || c > 0x7E) return 0;               /* text after the padding, or not ASCII */
            chars++;
        }
        if (!chars) return 0;
    }
    return n / 16;
}

static uint32_t fnv(uint32_t h, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

car_id_kind_t car_id_key(const uint8_t *calid, int calid_n, const uint8_t *cvn, int cvn_n, const char *protocol,
                         const uint8_t pids01[4], bool allow_legacy, char out[CAR_ID_KEY_LEN])
{
    out[0] = 0;
    int count = car_id_calid_count(calid, calid_n);
    if (!count) return CAR_ID_NONE;
    bool cvn_ok = cvn && cvn_n == 4 * count;
    for (int i = 0; cvn_ok && i < count; i++)
        cvn_ok = cvn[4 * i] | cvn[4 * i + 1] | cvn[4 * i + 2] | cvn[4 * i + 3];   /* 00000000: the ECU did not compute it */
    uint32_t h = 2166136261u;
    if (cvn_ok) {
        h = fnv(h, (const uint8_t *)"S", 1);
        h = fnv(h, calid, (size_t)calid_n);
        h = fnv(h, cvn, (size_t)cvn_n);
        snprintf(out, CAR_ID_KEY_LEN, "C1%08lX", (unsigned long)h);
        return CAR_ID_STRICT;
    }
    if (!allow_legacy) return CAR_ID_NONE;
    uint8_t proto = 0;                                                /* the last protocol digit: "A6" (auto) and "6" agree */
    for (const char *p = protocol; p && *p; p++) if (isxdigit((unsigned char)*p)) proto = (uint8_t)*p;
    static const uint8_t none[4];
    h = fnv(h, (const uint8_t *)"L", 1);
    h = fnv(h, calid, (size_t)calid_n);
    h = fnv(h, &proto, 1);
    h = fnv(h, pids01 ? pids01 : none, 4);
    snprintf(out, CAR_ID_KEY_LEN, "C0%08lX", (unsigned long)h);
    return CAR_ID_LEGACY;
}
