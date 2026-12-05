#include "obd_calid.h"
#include <string.h>

static bool valid_id(const uint8_t id[OBD_CALID_BYTES])
{
    bool padding = false;
    bool meaningful = false;
    for (size_t i = 0; i < OBD_CALID_BYTES; i++) {
        uint8_t c = id[i];
        if (!c) {
            padding = true;
            continue;
        }
        if (padding || c < 0x20 || c > 0x7E) return false;
        meaningful |= c != ' ' && c != '0';
    }
    return meaningful;
}

bool obd_calids_decode(const uint8_t *payload, size_t length, obd_calids_t *out)
{
    if (!out) return false;
    *out = (obd_calids_t){0};
    if (!payload || length < 3 || payload[0] != 0x49 || payload[1] != 0x04) return false;
    uint8_t count = payload[2];
    size_t bytes = (size_t)count * OBD_CALID_BYTES;
    if (!count || count > OBD_CALID_MAX || length != 3 + bytes) return false;
    for (size_t i = 0; i < count; i++)
        if (!valid_id(payload + 3 + i * OBD_CALID_BYTES)) return false;
    out->count = count;
    memcpy(out->ids, payload + 3, bytes);
    return true;
}

bool obd_calids_match(const obd_calids_t *expected, const obd_calids_t *observed)
{
    return expected && observed && expected->count > 0 && expected->count <= OBD_CALID_MAX &&
           expected->count == observed->count &&
           memcmp(expected->ids, observed->ids, (size_t)expected->count * OBD_CALID_BYTES) == 0;
}
