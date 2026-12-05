/* Host tests for main/car_id.c: the Mode 09 reply parser (ISO 15765-4 and the older buses), the CALID checks and the
 * learned-state key of a car without a VIN (strict CALID + CVN, opt-in legacy CALID, none). */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "car_id.h"
#include "obd_gate.h"

static int checks, fails;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

/* "1037394113" and six 0x00: a 10-character CALID in its 16-byte block */
static const uint8_t CAL1[16] = {'1','0','3','7','3','9','4','1','1','3',0,0,0,0,0,0};

static bool key_is_hex(const char *k)
{
    for (const char *p = k; *p; p++) if (!isxdigit((unsigned char)*p) || islower((unsigned char)*p)) return false;
    return strlen(k) > 8 && strlen(k) < 16;                          /* aol_glue_car keeps up to 15 hex digits */
}

int main(void)
{
    uint8_t b[64];

    /* ISO 15765-4, ATS0: length line 013 (19 bytes: 49 04 01 + 16), three frames, the last padded with 00 */
    const char *can1 = "013\r0:490401313033\r1:37333934313133\r2:00000000000000\r";
    int n = car_id_mode09(can1, 0x04, b, sizeof b);
    CHECK(n == 16 && !memcmp(b, CAL1, 16));
    CHECK(car_id_calid_count(b, n) == 1);
    /* the same with spaces (ATS1) and \n line ends */
    const char *can1s = "013\n0: 49 04 01 31 30 33\n1: 37 33 39 34 31 31 33\n2: 00 00 00 00 00 00 00\n";
    CHECK(car_id_mode09(can1s, 0x04, b, sizeof b) == 16 && !memcmp(b, CAL1, 16));
    /* without the length line the padding is kept, and 17 bytes are not a whole CALID */
    n = car_id_mode09("0:490401313033\r1:37333934313133\r2:00000000000000\r", 0x04, b, sizeof b);
    CHECK(n == 17 && car_id_calid_count(b, n) == 0);

    /* two CALIDs: 0x23 = 35 bytes = 49 04 02 + 32 */
    const char *can2 = "023\r0:490402414243\r1:44000000000000\r2:00000000000031\r3:32333435360000\r4:00000000000000\r5:00000000000000\r";
    n = car_id_mode09(can2, 0x04, b, sizeof b);
    CHECK(n == 32 && car_id_calid_count(b, n) == 2 && b[0] == 'A' && b[3] == 'D' && b[16] == '1' && b[21] == '6');

    /* ISO 9141-2 / ISO 14230-4: four lines of 49 04 <sequence> and four bytes */
    const char *k1 = "SEARCHING...\r49040131303337\r49040233393431\r49040331330000\r49040400000000\r";
    n = car_id_mode09(k1, 0x04, b, sizeof b);
    CHECK(n == 16 && !memcmp(b, CAL1, 16) && car_id_calid_count(b, n) == 1);
    /* lines out of order are not taken as the older format, and do not make a CALID */
    n = car_id_mode09("49040233393431\r49040131303337\r49040331330000\r49040400000000\r", 0x04, b, sizeof b);
    CHECK(car_id_calid_count(b, n) == 0);

    /* CVN: one 4-byte value, the same bytes on CAN (item count 01) and on the older buses (sequence 01) */
    n = car_id_mode09("490601A1B2C3D4\r", 0x06, b, sizeof b);
    CHECK(n == 4 && b[0] == 0xA1 && b[3] == 0xD4);
    n = car_id_mode09("49 06 01 A1 B2 C3 D4\r\r>", 0x06, b, sizeof b);
    CHECK(n == 4 && b[2] == 0xC3);
    /* the wrong PID, no answer, an answer cut to its header */
    CHECK(car_id_mode09("490601A1B2C3D4\r", 0x04, b, sizeof b) == -1);
    CHECK(car_id_mode09("NO DATA\r", 0x04, b, sizeof b) == -1);
    CHECK(car_id_mode09("4904\r", 0x04, b, sizeof b) == -1);
    CHECK(car_id_mode09(NULL, 0x04, b, sizeof b) == -1);
    /* out holds max bytes at most */
    CHECK(car_id_mode09(can1, 0x04, b, 5) == 5);

    /* CALID well-formedness */
    uint8_t bad[16];
    memcpy(bad, CAL1, 16); bad[12] = 'X';                              /* text after the padding */
    CHECK(car_id_calid_count(bad, 16) == 0);
    memcpy(bad, CAL1, 16); bad[2] = 0x07;                              /* not printable */
    CHECK(car_id_calid_count(bad, 16) == 0);
    memset(bad, 0, 16);                                                /* all padding */
    CHECK(car_id_calid_count(bad, 16) == 0);
    CHECK(car_id_calid_count(CAL1, 15) == 0 && car_id_calid_count(CAL1, 0) == 0 && car_id_calid_count(NULL, 16) == 0);

    /* keys */
    const uint8_t cvn[4] = {0xA1, 0xB2, 0xC3, 0xD4}, cvn2[4] = {0xA1, 0xB2, 0xC3, 0xD5}, cvn0[4] = {0};
    const uint8_t pids[4] = {0xBE, 0x3E, 0xB8, 0x11}, pids2[4] = {0xBE, 0x3E, 0xB8, 0x13};
    char k[CAR_ID_KEY_LEN], k2[CAR_ID_KEY_LEN];
    CHECK(car_id_key(CAL1, 16, cvn, 4, "A6", pids, false, k) == CAR_ID_STRICT && !strncmp(k, "C1", 2) && key_is_hex(k));
    CHECK(car_id_key(CAL1, 16, cvn, 4, "6", pids2, true, k2) == CAR_ID_STRICT && !strcmp(k, k2));   /* strict: CALID + CVN only */
    CHECK(car_id_key(CAL1, 16, cvn2, 4, "A6", pids, false, k2) == CAR_ID_STRICT && strcmp(k, k2));   /* new software, new key */
    /* no CVN, CVN 00000000, or a CVN count that does not match: strict refuses; legacy only when allowed */
    CHECK(car_id_key(CAL1, 16, NULL, -1, "A6", pids, false, k) == CAR_ID_NONE && k[0] == 0);
    CHECK(car_id_key(CAL1, 16, cvn0, 4, "A6", pids, false, k) == CAR_ID_NONE && k[0] == 0);
    uint8_t cvn8[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(car_id_key(CAL1, 16, cvn8, 8, "A6", pids, false, k) == CAR_ID_NONE);
    CHECK(car_id_key(CAL1, 16, NULL, -1, "A6", pids, true, k) == CAR_ID_LEGACY && !strncmp(k, "C0", 2) && key_is_hex(k));
    CHECK(car_id_key(CAL1, 16, cvn0, 4, "6", pids, true, k2) == CAR_ID_LEGACY && !strcmp(k, k2));   /* "A6" and "6" agree */
    CHECK(car_id_key(CAL1, 16, NULL, -1, "A6", pids2, true, k2) == CAR_ID_LEGACY && strcmp(k, k2)); /* other PIDs, other car */
    CHECK(car_id_key(CAL1, 16, NULL, -1, "A3", pids, true, k2) == CAR_ID_LEGACY && strcmp(k, k2));  /* other bus, other car */
    CHECK(car_id_key(CAL1, 16, NULL, -1, "A6", NULL, true, k2) == CAR_ID_LEGACY && key_is_hex(k2));
    /* a strict and a legacy key never collide with each other or with a VIN key (8 hex digits) */
    CHECK(car_id_key(CAL1, 16, cvn, 4, "A6", pids, true, k2) == CAR_ID_STRICT && strcmp(k, k2) && strlen(k2) == 10);
    /* nothing to key on */
    CHECK(car_id_key(bad, 16, cvn, 4, "A6", pids, true, k) == CAR_ID_NONE && k[0] == 0);
    CHECK(car_id_key(CAL1, -1, cvn, 4, "A6", pids, true, k) == CAR_ID_NONE && k[0] == 0);

    /* the requests pass the read-only gate and are not the identifying ones (the VIN and ECU name are) */
    CHECK(obd_req_allowed("0904") && obd_req_allowed("0906"));
    CHECK(!obd_req_private("0904") && !obd_req_private("0906") && obd_req_private("0902"));

    printf("car_id: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
