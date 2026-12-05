/* Rule-based diagnostic trouble code (DTC) analysis: decodes, describes, ranks and groups
 * faults so the Faults screen can present the most important ones first.
 * Pure C, no ESP-IDF dependencies: unit-tested on the host (tests/host). */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define FAULT_MAX        24
#define FAULT_GROUP_MAX  6

enum { SEV_LOW = 1, SEV_MEDIUM = 2, SEV_HIGH = 3, SEV_CRITICAL = 4 };
enum { DTC_STORED = 1, DTC_PENDING = 2, DTC_PERMANENT = 4 };

typedef struct {
    char        code[6];       /* "P0301" */
    uint8_t     severity;      /* SEV_* */
    uint8_t     sources;       /* DTC_* bitmask */
    bool        is_new;        /* first seen in this session */
    int8_t      group;         /* index into report.groups or -1 */
    const char *subsystem;     /* "ignition", "fuel", ... */
    char        desc[40];      /* standard meaning */
    const char *cause;         /* likely cause, short */
} fault_t;

typedef struct {
    const char *title;         /* "Lean on both banks" */
    const char *cause;         /* shared root cause */
    uint8_t     severity;
    uint8_t     members[8];    /* indices into report.faults */
    uint8_t     n;
} fault_group_t;

typedef struct {
    fault_t       faults[FAULT_MAX];   /* ranked, most important first */
    uint8_t       n;
    fault_group_t groups[FAULT_GROUP_MAX];
    uint8_t       ngroups;
    uint8_t       max_severity;        /* 0 when no faults */
    uint8_t       new_serious;         /* new faults with severity >= SEV_HIGH since the previous analysis */
    bool          mil_on;
    char          insight[80];         /* one-line summary for the screen */
} fault_report_t;

/* Convert raw DTC bytes (pairs) into "P0300 P0171". Returns number of codes. */
int  dtc_bytes_to_string(const uint8_t *b, int n, char *out, size_t out_sz);

/* Decode the adapter's whole reply to Mode 03, 07 or 0A (echo 0x43, 0x47 or 0x4A) into "P0300 P0171". The reply is
   read one message at a time: a line is one computer's single-frame answer, and a frame-length line ("00A") followed by
   "0:", "1:" ... lines is one multi-frame answer. A message counts only when it starts with the echo byte, so the echo
   is never decoded as a code. On CAN (can = true) the byte after the echo is the code count (ISO 15765-4); otherwise
   the rest of the message is code pairs. 00 00 pairs are padding. A code reported by several computers is listed once.
   "NO DATA", an empty reply and a count of 0 give "". Returns the number of codes. */
int  dtc_parse_reply(const char *resp, uint8_t echo, bool can, char *out, size_t out_sz);

/* Forget which codes have been seen (call at session start). */
void fault_engine_reset(void);

/* Analyse the three space-separated code lists. Any may be NULL or empty. */
void fault_engine_analyse(const char *stored, const char *pending, const char *permanent, bool mil_on, fault_report_t *out);

const char *fault_severity_name(uint8_t sev);   /* "LOW" .. "CRITICAL" */
