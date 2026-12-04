#include "obd_multi.h"
#include <stdbool.h>

int obd_multi_split(const uint8_t *b, int nb, const uint8_t *asked, int k, const uint8_t len[256], uint8_t *pid_out,
                    uint8_t *off_out, int max)
{
    int at = 0, n = 0;
    while (at < nb) {
        uint8_t pid = b[at];
        bool ok = false;
        for (int i = 0; i < k; i++) if (asked[i] == pid) ok = true;
        int L = len[pid];
        if (!ok || L <= 0 || at + 1 + L > nb || n >= max) return -1;
        for (int i = 0; i < n; i++) if (pid_out[i] == pid) return -1;   /* each asked PID once: a repeat means a bad split */
        pid_out[n] = pid; off_out[n] = (uint8_t)(at + 1); n++;
        at += 1 + L;
    }
    return n ? n : -1;
}

int obd_multi_frames(int bytes) { return bytes <= 7 ? 1 : 1 + bytes / 7; }
