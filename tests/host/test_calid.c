#include <stdio.h>
#include <string.h>
#include "obd_calid.h"

static int checks, failures;
#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; fprintf(stderr, "FAIL:%d: %s\n", __LINE__, #cond); } \
} while (0)

static const uint8_t short_id[OBD_CALID_BYTES] = "TEST-CALID";
static const uint8_t full_id[] = "TEST-CALID-ABCDE";

static void make_reply(uint8_t *reply, size_t count)
{
    reply[0] = 0x49;
    reply[1] = 0x04;
    reply[2] = count;
    for (size_t i = 0; i < count; i++)
        memcpy(reply + 3 + OBD_CALID_BYTES * i, i % 2 ? full_id : short_id, OBD_CALID_BYTES);
}

static void test_valid_replies(void)
{
    uint8_t reply[3 + OBD_CALID_MAX * OBD_CALID_BYTES];
    obd_calids_t actual;
    for (size_t count = 1; count <= OBD_CALID_MAX; count++) {
        make_reply(reply, count);
        CHECK(obd_calids_decode(reply, 3 + count * OBD_CALID_BYTES, &actual));
        CHECK(actual.count == count);
        CHECK(memcmp(actual.ids, reply + 3, count * OBD_CALID_BYTES) == 0);
    }
}

static void test_invalid_replies(void)
{
    uint8_t reply[3 + (OBD_CALID_MAX + 1) * OBD_CALID_BYTES];
    obd_calids_t actual;
    make_reply(reply, 1);
    const size_t len = 3 + OBD_CALID_BYTES;
    for (size_t truncated = 0; truncated < len; truncated++) {
        CHECK(!obd_calids_decode(reply, truncated, &actual));
        CHECK(actual.count == 0);
    }
    CHECK(!obd_calids_decode(reply, len + 1, &actual));
    CHECK(!obd_calids_decode(NULL, len, &actual));
    CHECK(!obd_calids_decode(reply, len, NULL));
    reply[0] = 0x7F;
    CHECK(!obd_calids_decode(reply, len, &actual));
    reply[0] = 0x49;
    reply[1] = 0x06;
    CHECK(!obd_calids_decode(reply, len, &actual));
    reply[1] = 0x04;
    reply[2] = 0;
    CHECK(!obd_calids_decode(reply, 3, &actual));
    reply[2] = 2;
    CHECK(!obd_calids_decode(reply, len, &actual));
    make_reply(reply, OBD_CALID_MAX + 1);
    CHECK(!obd_calids_decode(reply, sizeof reply, &actual));

    make_reply(reply, 1);
    CHECK(obd_calids_decode(reply, len, &actual) && actual.count == 1);
    reply[len - 1] = 'Z';  /* Printable data after a NUL pad. */
    CHECK(!obd_calids_decode(reply, len, &actual) && actual.count == 0);
    make_reply(reply, 1);
    reply[3] = 0x1F;
    CHECK(!obd_calids_decode(reply, len, &actual));
    reply[3] = 0xFF;
    CHECK(!obd_calids_decode(reply, len, &actual));
    memset(reply + 3, 0, OBD_CALID_BYTES);
    CHECK(!obd_calids_decode(reply, len, &actual));
    memset(reply + 3, ' ', OBD_CALID_BYTES);
    CHECK(!obd_calids_decode(reply, len, &actual));
    memset(reply + 3, '0', OBD_CALID_BYTES);
    CHECK(!obd_calids_decode(reply, len, &actual));
}

static void test_exact_matching(void)
{
    uint8_t reply[3 + 2 * OBD_CALID_BYTES];
    obd_calids_t left, right;
    make_reply(reply, 2);
    CHECK(obd_calids_decode(reply, sizeof reply, &left));
    CHECK(obd_calids_decode(reply, sizeof reply, &right));
    CHECK(obd_calids_match(&left, &right));
    reply[3] = 't';
    CHECK(obd_calids_decode(reply, sizeof reply, &right));
    CHECK(!obd_calids_match(&left, &right));
    make_reply(reply, 2);
    reply[3 + sizeof "TEST-CALID" - 1] = ' ';
    CHECK(obd_calids_decode(reply, sizeof reply, &right));
    CHECK(!obd_calids_match(&left, &right));
    memcpy(reply + 3, full_id, OBD_CALID_BYTES);
    memcpy(reply + 3 + OBD_CALID_BYTES, short_id, OBD_CALID_BYTES);
    CHECK(obd_calids_decode(reply, sizeof reply, &right));
    CHECK(!obd_calids_match(&left, &right));
    right.count = 1;
    CHECK(!obd_calids_match(&left, &right));
    left.count = right.count = 0;
    CHECK(!obd_calids_match(&left, &right));
    left.count = right.count = OBD_CALID_MAX + 1;
    CHECK(!obd_calids_match(&left, &right));
}

int main(void)
{
    test_valid_replies();
    test_invalid_replies();
    test_exact_matching();
    printf("CALID: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
