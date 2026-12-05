/* Which car is this, for the learned state, when the car does not give its VIN (Mode 09 PID 02).
 *
 * SAE J1979 Mode 09: PID 04 is the calibration ID (CALID, 16 ASCII bytes each, unused bytes 0x00) and PID 06 the
 * calibration verification number (CVN, 4 bytes each); an ECU reporting both gives one CVN per CALID.
 *   strict: CALID and a matching CVN count. The key changes when the engine software changes.
 *   legacy (opt-in, older engines without CVN): CALID, the protocol and the Mode 01 PIDs 01-20 the ECU supports.
 *   neither: no key. The drive runs with the generic models and without per-car learning.
 * The key is an FNV-1a hash; the CALID and CVN are not written anywhere. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CAR_ID_KEY_LEN 12

typedef enum { CAR_ID_NONE = 0, CAR_ID_STRICT, CAR_ID_LEGACY } car_id_kind_t;

/* Data bytes of a Mode 09 reply to "09<pid>", in order, without the 49 <pid> header, the CAN item count or the
   per-line sequence bytes of the older buses. Returns the byte count, or -1 if the reply holds no such answer. */
int car_id_mode09(const char *resp, uint8_t pid, uint8_t *out, size_t max);

/* The number of CALIDs in n bytes if they are well formed (whole 16-byte blocks of printable ASCII padded with 0x00,
   at least one character each), else 0. */
int car_id_calid_count(const uint8_t *calid, int n);

/* Chooses the key: strict when cvn holds 4 bytes per CALID, legacy when allow_legacy, else none (out = ""). protocol is
   the ELM ATDPN answer; pids01 the four bytes of the 0100 answer (NULL = unknown). */
car_id_kind_t car_id_key(const uint8_t *calid, int calid_n, const uint8_t *cvn, int cvn_n, const char *protocol,
                         const uint8_t pids01[4], bool allow_legacy, char out[CAR_ID_KEY_LEN]);
