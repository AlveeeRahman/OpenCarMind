#include "mem_level.h"

static mem_level_t mem_raw(uint32_t f, uint32_t b, uint32_t extra)
{
    if (f < MEM_CRIT_FREE + extra || b < MEM_CRIT_BLOCK + extra) return MEM_CRITICAL;
    if (f < MEM_LOW_FREE + extra || b < MEM_LOW_BLOCK + extra) return MEM_LOW;
    return MEM_OK;
}

mem_level_t mem_classify(uint32_t free_b, uint32_t largest_b, mem_level_t prev)
{
    mem_level_t now = mem_raw(free_b, largest_b, 0);
    if (now >= prev) return now;                       /* worse or the same: at once */
    return mem_raw(free_b, largest_b, MEM_HYST);       /* better: only with the margin */
}

bool mem_admit(uint32_t free_b, uint32_t largest_b, uint32_t need)
{
    return need <= largest_b && free_b >= need && free_b - need >= MEM_LOW_FREE;
}

const char *mem_level_name(mem_level_t l) { return l == MEM_OK ? "ok" : l == MEM_LOW ? "low" : "critical"; }
