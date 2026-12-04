/* Multi-PID mode-01 replies (SAE J1979: a service 01 request may carry up to six PIDs; the reply holds each supported
 * PID followed by its data, in any order, unsupported PIDs left out). Pure functions, host-tested. */
#pragma once
#include <stdint.h>

/* The bytes after the 0x41 must split exactly into (PID, data) pairs of PIDs from asked[0..k), each PID once, each with
   its length len[pid] (> 0, learnt from single-PID replies). On success writes each PID and the offset of its data into
   pid_out/off_out and returns the pair count (>= 1); -1 otherwise. */
int obd_multi_split(const uint8_t *b, int nb, const uint8_t *asked, int k, const uint8_t len[256], uint8_t *pid_out,
                    uint8_t *off_out, int max);
/* ISO-TP frames a reply of `bytes` payload bytes takes on CAN: a single frame holds 7 bytes; otherwise a first frame of
   6 and consecutive frames of 7 each, so 1 + ceil((bytes - 6) / 7) = 1 + bytes / 7 (integer division). */
int obd_multi_frames(int bytes);
