#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    ELM_FILTER_ACTIVE,
    ELM_FILTER_STOPPING,
    ELM_FILTER_LINK_CHANGED
} elm_filter_link_t;

typedef struct {
    int (*command)(uint32_t epoch, const char *cmd, char *out, size_t cap, uint32_t timeout_ms);
    elm_filter_link_t (*link)(uint32_t epoch);
} elm_filter_io_t;

enum {
    ELM_FILTER_FAILED = -1,
    ELM_FILTER_DISCONNECTED = -2,
    ELM_FILTER_UNSUPPORTED = -3,
    ELM_FILTER_RESET_REQUIRED = -4
};

bool elm_filter_address_valid(const char *address);
/* ATZ returns an adapter banner. An ACK alone does not confirm a reset. */
bool elm_filter_reset_reply(const char *reply);

/* Read with a physical TX/RX pair on one adapter link, with the caller holding
 * the command lock. The caller must reset the adapter before ordinary traffic
 * after RESET_REQUIRED or DISCONNECTED. Returns a positive length on success. */
int elm_filter_read(const elm_filter_io_t *io, uint32_t epoch, const char *address,
                    const char *query, char *out, size_t cap, uint32_t timeout_ms);
