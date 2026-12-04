/* Host tests for 2.6: display units from the Wi-Fi region (issue #56: US and UK gallons), the read-only request gate and
 * VIN privacy (obd_gate.c), multi-PID reply splitting (obd_multi.c) and the RAM pressure levels (mem_level.c). */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "nvs.h"
#include "status.h"
#include "units.h"
#include "obd_gate.h"
#include "obd_multi.h"
#include "mem_level.h"

static int checks, fails;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

app_status_t g_status;
SemaphoreHandle_t g_status_mutex;
static char s_last_event[160];
void sys_event(event_level_t lvl, const char *fmt, ...)
{
    (void)lvl;
    va_list ap; va_start(ap, fmt); vsnprintf(s_last_event, sizeof s_last_event, fmt, ap); va_end(ap);
}

/* NVS: a few keys, one int8 each, namespace ignored (only "units" is used here) */
static struct { char key[16]; int8_t v; int set; } s_nvs[8];
static int s_nvs_ok = 1;
esp_err_t nvs_open(const char *ns, nvs_open_mode_t mode, nvs_handle_t *h) { (void)ns; (void)mode; *h = 1; return s_nvs_ok ? ESP_OK : ESP_FAIL; }
esp_err_t nvs_get_i8(nvs_handle_t h, const char *key, int8_t *v)
{
    (void)h;
    for (int i = 0; i < 8; i++) if (s_nvs[i].set && !strcmp(s_nvs[i].key, key)) { *v = s_nvs[i].v; return ESP_OK; }
    return ESP_FAIL;
}
esp_err_t nvs_set_i8(nvs_handle_t h, const char *key, int8_t v)
{
    (void)h;
    for (int i = 0; i < 8; i++) if (!s_nvs[i].set || !strcmp(s_nvs[i].key, key)) {
        snprintf(s_nvs[i].key, sizeof s_nvs[i].key, "%s", key); s_nvs[i].v = v; s_nvs[i].set = 1; return ESP_OK;
    }
    return ESP_FAIL;
}
esp_err_t nvs_commit(nvs_handle_t h) { (void)h; return ESP_OK; }
void nvs_close(nvs_handle_t h) { (void)h; }
static void nvs_wipe(void) { memset(s_nvs, 0, sizeof s_nvs); }

static int near(double a, double b, double tol) { return fabs(a - b) <= tol; }

static void test_units_region(void)
{
    /* every 802.11d code the firmware maps to US units, and the UK; the third character (environment) is ignored */
    const char *us[] = {"US", "PR", "GU", "VI", "AS", "MP", "us", "US ", "USO", "USI"};
    for (size_t i = 0; i < sizeof us / sizeof *us; i++) CHECK(units_from_country(us[i]) == UNITS_US);
    CHECK(units_from_country("GB") == UNITS_UK && units_from_country("gb") == UNITS_UK && units_from_country("GB ") == UNITS_UK);
    CHECK(units_from_country("IE") == UNITS_METRIC);       /* Ireland: metric, not UK */
    CHECK(units_from_country("CA") == UNITS_METRIC && units_from_country("DE") == UNITS_METRIC);
    CHECK(units_from_country("01") == -1 && units_from_country("") == -1 && units_from_country(NULL) == -1);
    CHECK(units_from_timezone("GMT0BST,M3.5.0/1,M10.5.0") == UNITS_UK);
    CHECK(units_from_timezone("EST5EDT,M3.2.0,M11.1.0") == -1);

    /* the two gallons: 12 km/L is 28.22 US mpg and 33.90 UK mpg (1 mi = 1.609344 km) */
    CHECK(near(econ_to_unit(12, UNITS_US), 12 * 3.785411784 / 1.609344, 1e-3));
    CHECK(near(econ_to_unit(12, UNITS_UK), 12 * 4.54609 / 1.609344, 1e-3));
    CHECK(near(econ_to_unit(12, UNITS_UK) / econ_to_unit(12, UNITS_US), 4.54609 / 3.785411784, 1e-5));   /* 1.20095 */
    CHECK(!strcmp(units_econ_label(UNITS_US), "mpg") && !strcmp(units_econ_label(UNITS_UK), "MPG (UK)"));
    CHECK(!strcmp(units_econ_label(UNITS_METRIC), "km/L"));
}

static void test_units_flow(void)
{
    /* a new board: metric until Wi-Fi says where it is */
    nvs_wipe(); units_init();
    CHECK(units_current() == UNITS_METRIC);
    units_detect("", "");                                   /* nothing broadcast, no time zone: stays metric, tries again */
    CHECK(units_current() == UNITS_METRIC);
    units_detect("US", "");
    CHECK(units_current() == UNITS_US && g_status.units == UNITS_US);
    CHECK(strstr(s_last_event, "US mpg") != NULL);
    units_detect("GB", "GMT0BST,M3.5.0/1,M10.5.0");        /* decided once: a trip abroad does not flip it */
    CHECK(units_current() == UNITS_US);
    /* config.json "units" wins over the detected choice, and "auto" (-1) returns to it */
    units_set_override(UNITS_METRIC);
    CHECK(units_current() == UNITS_METRIC);
    units_set_override(UNITS_UK);
    CHECK(units_current() == UNITS_UK && g_status.units == UNITS_UK);
    units_set_override(-1);
    CHECK(units_current() == UNITS_US);
    units_set_override(7);                                  /* out of range: ignored */
    CHECK(units_current() == UNITS_US);
}

static void test_units_uk(void)
{
    /* units.c keeps its state in statics, so these runs go through NVS as a reboot would */
    nvs_wipe(); nvs_set_i8(1, "lock", UNITS_UK); units_init();
    CHECK(units_current() == UNITS_UK);
    CHECK(!strcmp(units_econ_label(units_current()), "MPG (UK)"));
    nvs_wipe(); nvs_set_i8(1, "lock", UNITS_US); nvs_set_i8(1, "ovr", UNITS_METRIC); units_init();
    CHECK(units_current() == UNITS_METRIC);                 /* a stored override still wins after a reboot */
}

static void test_gate(void)
{
    const char *ok[] = {"0100", "010C", "010C1", "010C0D111", "010C0D11050642", "0105060742101", "03", "07", "0A", "0902", "0904",
                        "0906", "0900", "2101", "222813", "22F1902813", "ATZ", "ATE0", "ATSP0", "ATSP6", "ATTP7", "ATSH7E0",
                        "ATSH18DA10F1", "ATCRA7E8", "ATCRA", "ATAR", "ATDPN", "ATRV", "ATI", "AT@1", "STI", "STDI", "!?", "atz"};
    for (size_t i = 0; i < sizeof ok / sizeof *ok; i++) { int a = obd_req_allowed(ok[i]); CHECK(a); if (!a) printf("  refused %s\n", ok[i]); }
    const char *no[] = {"04", "14", "14FF00", "1003", "1001", "1101", "2701", "2EF19000", "2F", "3101", "3E00", "3B01", "19",
                        "0100000000000000", "010C0", "01", "01C", "0902AB", "ATMA", "ATCAF0", "ATPP", "ATBRD", "ATWS", "ATD",
                        "ATSP", "ATSPA", "ATSH7E", "ATSHXYZ", "AT", "", "01 0C", "zz", NULL};
    for (size_t i = 0; i < sizeof no / sizeof *no; i++) { int a = obd_req_allowed(no[i]); CHECK(!a); if (a) printf("  allowed %s\n", no[i] ? no[i] : "NULL"); }
    /* identity requests: their replies never reach a log */
    CHECK(obd_req_private("0902") && obd_req_private("090D") && obd_req_private("22F190") && obd_req_private("22F18C"));
    CHECK(obd_req_private("222813F190") && obd_req_private("22f190"));
    CHECK(!obd_req_private("0904") && !obd_req_private("0906") && !obd_req_private("222813") && !obd_req_private("010C"));
    /* model year from VIN character 10 (and character 7 for the 30-year cycle) */
    CHECK(vin_model_year("1HGCM82633A004352") == 2003);
    CHECK(vin_model_year("5YJ3E1EA7KF317000") == 2019);
    CHECK(vin_model_year("1G1ZT53826F109149") == 2006);
    CHECK(vin_model_year("WVWZZZ1KZAW000001") == 2010);
    CHECK(vin_model_year("") == 0 && vin_model_year(NULL) == 0 && vin_model_year("1HGCM82633A00435") == 0);
    CHECK(vin_model_year("1HGCM82633I004352") == 0);        /* I, O, Q never appear in a VIN */
}

static void test_multi(void)
{
    uint8_t len[256] = {0};
    len[0x0C] = 2; len[0x0D] = 1; len[0x11] = 1; len[0x10] = 2;
    const uint8_t asked[] = {0x0C, 0x0D, 0x11};
    uint8_t pid[6], off[6];
    const uint8_t r1[] = {0x0C, 0x1A, 0xF8, 0x0D, 0x40, 0x11, 0x20};
    CHECK(obd_multi_split(r1, sizeof r1, asked, 3, len, pid, off, 6) == 3 && pid[0] == 0x0C && off[0] == 1 && pid[2] == 0x11 && off[2] == 6);
    const uint8_t r2[] = {0x11, 0x20, 0x0C, 0x1A, 0xF8};    /* any order, an unsupported PID left out */
    CHECK(obd_multi_split(r2, sizeof r2, asked, 3, len, pid, off, 6) == 2 && pid[0] == 0x11 && pid[1] == 0x0C);
    const uint8_t r3[] = {0x0C, 0x1A};                      /* cut short */
    CHECK(obd_multi_split(r3, sizeof r3, asked, 3, len, pid, off, 6) == -1);
    const uint8_t r4[] = {0x10, 0x01, 0x02};                /* a PID that was not asked */
    CHECK(obd_multi_split(r4, sizeof r4, asked, 3, len, pid, off, 6) == -1);
    const uint8_t r5[] = {0x0D, 0x40, 0x0D, 0x41};          /* the same PID twice: a bad split */
    CHECK(obd_multi_split(r5, sizeof r5, asked, 3, len, pid, off, 6) == -1);
    const uint8_t r6[] = {0x0C, 0x1A, 0xF8, 0x0D, 0x40, 0x11, 0x20, 0x00};   /* a trailing byte */
    CHECK(obd_multi_split(r6, sizeof r6, asked, 3, len, pid, off, 6) == -1);
    CHECK(obd_multi_split(r1, 0, asked, 3, len, pid, off, 6) == -1);
    /* ISO-TP frames: single frame 7 bytes, then a first frame of 6 and consecutive frames of 7 */
    for (int b = 1; b <= 60; b++) {
        int frames = 1, left = b <= 7 ? 0 : b - 6;         /* count them: first frame 6 bytes, then 7 per frame */
        while (left > 0) { frames++; left -= 7; }
        CHECK(obd_multi_frames(b) == frames);
    }
    CHECK(obd_multi_frames(7) == 1 && obd_multi_frames(8) == 2 && obd_multi_frames(13) == 2 && obd_multi_frames(14) == 3 && obd_multi_frames(20) == 3);
}

static void test_mem(void)
{
    CHECK(mem_classify(20000, 10000, MEM_OK) == MEM_OK);
    CHECK(mem_classify(6000, 10000, MEM_OK) == MEM_LOW);
    CHECK(mem_classify(20000, 3000, MEM_OK) == MEM_LOW);
    CHECK(mem_classify(3000, 10000, MEM_OK) == MEM_CRITICAL);
    CHECK(mem_classify(6500, 10000, MEM_LOW) == MEM_LOW);   /* better, but not by MEM_HYST: stays low */
    CHECK(mem_classify(7200, 10000, MEM_LOW) == MEM_OK);
    CHECK(mem_classify(4000, 10000, MEM_CRITICAL) == MEM_CRITICAL);   /* low now, but not past the critical margin */
    CHECK(mem_classify(4200, 10000, MEM_CRITICAL) == MEM_LOW);
    CHECK(mem_admit(12000, 8000, 4096) && !mem_admit(9000, 8000, 4096) && !mem_admit(20000, 3000, 4096));
    CHECK(!strcmp(mem_level_name(MEM_CRITICAL), "critical"));
}

int main(void)
{
    test_units_region();
    test_units_flow();
    test_units_uk();
    test_gate();
    test_multi();
    test_mem();
    printf("units_gate: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
