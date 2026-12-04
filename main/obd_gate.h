/* Read-only request gate and VIN privacy for everything elm_transact() sends to the adapter.
 *
 * obd_req_allowed(): true when cmd may go to the adapter. OBD requests: services 01 02 03 06 07 09 0A 21 22 only, hex,
 * no spaces, an optional single response-count digit at the end. AT commands: only the read-only set this firmware
 * sends (ATZ ATE0 ATL0 ATS0 ATH0 ATH1 ATAT1 ATST32 ATSP0..9 ATTP1..9 ATI ATDPN ATRV AT@1 AT@2 ATIGN ATDP ATSH<3/6/8 hex>,
 * the CAN receive filter ATCRA / ATCRA<3 or 8 hex> / ATAR), the STN chip's STI and STDI, and the LELink version query
 * "!?". Everything else is refused, including custom PIDs set in config.json: no 04 (clear DTCs), 10 (session),
 * 11 (reset), 14 (clear), 19, 27 (security), 2E (write), 2F (I/O control), 31 (routine), 3B, 3E and no other AT command.
 *
 * obd_req_private(): requests whose replies identify the car or its owner: 09 02 (VIN), 09 0D (engine serial number),
 * and 22 with the identification DIDs F18B, F18C, F190, F198, F199, F19D (ISO 14229-1 annex C). Their replies never
 * reach a log or the raw capture.
 *
 * vin_model_year(): the model year from VIN character 10 (and character 7 for the 30-year cycle), 0 when unknown. */
#pragma once
#include <stdbool.h>

bool obd_req_allowed(const char *cmd);
bool obd_req_private(const char *cmd);
int  vin_model_year(const char *vin);
