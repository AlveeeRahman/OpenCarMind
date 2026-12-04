#include "obd_gate.h"
#include <ctype.h>
#include <string.h>
#include <strings.h>

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static bool all_hex(const char *s)
{
    if (!*s) return false;
    for (; *s; s++) if (!isxdigit((unsigned char)*s)) return false;
    return true;
}

static int hexbyte(const char *p)
{
    int hi = hexval(p[0]), lo = hi < 0 ? -1 : hexval(p[1]);
    return (hi < 0 || lo < 0) ? -1 : hi << 4 | lo;
}

bool obd_req_allowed(const char *cmd)
{
    if (!cmd) return false;
    size_t L = strlen(cmd);
    if (L < 2 || L > 16) return false;
    if (strcmp(cmd, "!?") == 0) return true;                  /* LELink firmware-version query, read-only */
    if (strcasecmp(cmd, "STI") == 0 || strcasecmp(cmd, "STDI") == 0) return true;   /* STN firmware / hardware id */

    if (toupper((unsigned char)cmd[0]) == 'A' && toupper((unsigned char)cmd[1]) == 'T') {
        const char *a = cmd + 2;
        static const char *const exact[] = {"Z", "E0", "L0", "S0", "H0", "H1", "AT1", "ST32", "I", "DPN", "RV",
                                            "@1", "@2", "IGN", "DP"};
        for (size_t i = 0; i < sizeof exact / sizeof exact[0]; i++)
            if (strcasecmp(a, exact[i]) == 0) return true;
        char c0 = (char)toupper((unsigned char)a[0]), c1 = (char)toupper((unsigned char)a[1]);
        if (c0 == 'S' && c1 == 'P') return a[2] >= '0' && a[2] <= '9' && a[3] == 0;   /* set protocol (init, ATSP0) */
        if (c0 == 'T' && c1 == 'P') return a[2] >= '1' && a[2] <= '9' && a[3] == 0;   /* try protocol (init fallback) */
        if (c0 == 'S' && c1 == 'H') {                                                 /* set header */
            size_t h = strlen(a + 2);
            return (h == 3 || h == 6 || h == 8) && all_hex(a + 2);
        }
        /* CAN receive filter (ELM327 datasheet, CRA and AR): which replies the adapter shows. Nothing goes to the car.
           ATCRA alone and ATAR restore the default filter. */
        if (strcasecmp(a, "AR") == 0 || strcasecmp(a, "CRA") == 0) return true;
        if (c0 == 'C' && c1 == 'R' && toupper((unsigned char)a[2]) == 'A') {
            size_t h = strlen(a + 3);
            return (h == 3 || h == 8) && all_hex(a + 3);
        }
        return false;
    }

    if (!all_hex(cmd)) return false;
    int svc = hexbyte(cmd);
    size_t data = L - 2;
    if (data % 2) {                                          /* one trailing digit = ELM response count, 1..F */
        if (cmd[L - 1] == '0') return false;
        data--;
    }
    switch (svc) {
    case 0x03: case 0x07: case 0x0A: return data == 0;                     /* stored / pending / permanent DTCs */
    case 0x01: return data >= 2 && data <= 12;                             /* current data, up to 6 PIDs */
    case 0x02: return data >= 4 && data <= 12 && data % 4 == 0;           /* freeze frame: PID + frame pairs */
    case 0x06: case 0x09: case 0x21: return data == 2;                     /* test results, vehicle info, local id */
    case 0x22: return data >= 4 && data <= 12 && data % 4 == 0;           /* read data by identifier, up to 3 DIDs */
    default:   return false;
    }
}

bool obd_req_private(const char *cmd)
{
    if (!cmd || !all_hex(cmd)) return false;
    size_t L = strlen(cmd);
    int svc = hexbyte(cmd);
    if (svc == 0x09 && L >= 4) {
        int id = hexbyte(cmd + 2);
        return id == 0x02 || id == 0x0D;
    }
    if (svc == 0x22) {
        static const char *const dids[] = {"F18B", "F18C", "F190", "F198", "F199", "F19D"};
        for (size_t at = 2; at + 4 <= L; at += 4)
            for (size_t i = 0; i < sizeof dids / sizeof dids[0]; i++)
                if (strncasecmp(cmd + at, dids[i], 4) == 0) return true;
    }
    return false;
}

int vin_model_year(const char *vin)
{
    if (!vin || strlen(vin) != 17) return 0;
    for (int i = 0; i < 17; i++) {
        char c = (char)toupper((unsigned char)vin[i]);
        if (!isalnum((unsigned char)c) || c == 'I' || c == 'O' || c == 'Q') return 0;
    }
    static const char CODES[] = "ABCDEFGHJKLMNPRSTVWXY123456789";       /* 1980 .. 2009, then the cycle repeats */
    const char *p = strchr(CODES, toupper((unsigned char)vin[9]));
    if (!p) return 0;
    int year = 1980 + (int)(p - CODES);
    if (isalpha((unsigned char)vin[6]) || year < 1996) year += 30;
    return year;
}
