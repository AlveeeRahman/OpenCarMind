#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OBD_CALID_BYTES 16
#define OBD_CALID_MAX 4

typedef struct {
    uint8_t count;
    uint8_t ids[OBD_CALID_MAX][OBD_CALID_BYTES];
} obd_calids_t;

/* Parse a complete ISO 15765-4 application payload: 49 04, item count,
 * then exactly 16 bytes per CALID. Clears out on failure. */
bool obd_calids_decode(const uint8_t *payload, size_t length, obd_calids_t *out);

/* Compare two decoded, nonempty lists byte for byte, in ECU reply order. */
bool obd_calids_match(const obd_calids_t *expected, const obd_calids_t *observed);
