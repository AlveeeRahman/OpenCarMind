#include "elm_filter.h"
#include <ctype.h>
#include <string.h>
#include <strings.h>

static bool physical_id(const char *id)
{
    return id[0] >= '0' && id[0] <= '7' && isxdigit((unsigned char)id[1]) &&
           isxdigit((unsigned char)id[2]) && strncasecmp(id, "7DF", 3) != 0;
}

bool elm_filter_address_valid(const char *address)
{
    return address && strlen(address) == 7 && address[3] == '/' &&
           physical_id(address) && physical_id(address + 4) &&
           strncasecmp(address, address + 4, 3) != 0;
}

bool elm_filter_reset_reply(const char *reply)
{
    reply += strspn(reply, " \t\r\n");
    return strncmp(reply, "ELM327", 6) == 0 || strncmp(reply, "STN", 3) == 0 ||
           strncmp(reply, "OBDLink", 7) == 0;
}

static int discard(char *out, int rc)
{
    out[0] = '\0';
    return rc;
}

int elm_filter_read(const elm_filter_io_t *io, uint32_t epoch, const char *address,
                    const char *query, char *out, size_t cap, uint32_t timeout_ms)
{
    if (!out || !cap) return ELM_FILTER_FAILED;
    out[0] = '\0';
    if (!elm_filter_address_valid(address)) return ELM_FILTER_FAILED;

    elm_filter_link_t link = io->link(epoch);
    if (link == ELM_FILTER_LINK_CHANGED) return ELM_FILTER_DISCONNECTED;
    if (link != ELM_FILTER_ACTIVE) return ELM_FILTER_FAILED;

    char ack[64], header[] = "ATSH000", filter[] = "ATCRA000";
    memcpy(header + 4, address, 3);
    memcpy(filter + 5, address + 4, 3);
    int rc = io->command(epoch, header, ack, sizeof ack, timeout_ms);
    link = io->link(epoch);
    if (link == ELM_FILTER_LINK_CHANGED) return ELM_FILTER_DISCONNECTED;
    if (rc < 0) return ELM_FILTER_RESET_REQUIRED;
    if (rc != 2 || strcmp(ack, "OK") || link != ELM_FILTER_ACTIVE) return ELM_FILTER_FAILED;

    int set = io->command(epoch, filter, ack, sizeof ack, timeout_ms);
    bool accepted = set == 2 && strcmp(ack, "OK") == 0;
    link = io->link(epoch);
    if (link == ELM_FILTER_LINK_CHANGED) return ELM_FILTER_DISCONNECTED;
    int length = 0;
    if (accepted && link == ELM_FILTER_ACTIVE)
        length = io->command(epoch, query, out, cap, timeout_ms);
    if (io->link(epoch) == ELM_FILTER_LINK_CHANGED) return discard(out, ELM_FILTER_DISCONNECTED);
    /* A stopped or failed read can still leave the filter set on this link. */
    int restore = io->command(epoch, "ATCRA", ack, sizeof ack, timeout_ms);
    link = io->link(epoch);
    if (link == ELM_FILTER_LINK_CHANGED) return discard(out, ELM_FILTER_DISCONNECTED);
    /* Without a prompt, an apparent restore ACK could belong to an earlier command. */
    if (set < 0 || length < 0 || restore != 2 || strcmp(ack, "OK"))
        return discard(out, ELM_FILTER_RESET_REQUIRED);
    if (!accepted) return discard(out, ELM_FILTER_UNSUPPORTED);
    if (!length || link != ELM_FILTER_ACTIVE) return discard(out, ELM_FILTER_FAILED);
    return length;
}
