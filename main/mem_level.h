/* Internal-RAM pressure levels (pure, host-tested). The level drops to LOW or CRITICAL as soon as free internal heap or
 * its largest block falls under a threshold, and climbs back only once both figures clear the threshold by MEM_HYST,
 * so it does not flap around a threshold. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { MEM_OK = 0, MEM_LOW, MEM_CRITICAL } mem_level_t;
#define MEM_LOW_FREE     6144u    /* the S3 idles at about 9.8 KB free, largest block 7 KB, with every task running */
#define MEM_LOW_BLOCK    3072u
#define MEM_CRIT_FREE    3072u
#define MEM_CRIT_BLOCK   1536u
#define MEM_HYST         1024u

mem_level_t mem_classify(uint32_t free_b, uint32_t largest_b, mem_level_t prev);
/* Admission: an allocation of need bytes may start when it fits the largest block and leaves at least MEM_LOW_FREE. */
bool        mem_admit(uint32_t free_b, uint32_t largest_b, uint32_t need);
const char *mem_level_name(mem_level_t l);
