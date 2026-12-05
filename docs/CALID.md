# OBD calibration ID replies

The calibration ID decoder accepts one complete ISO 15765-4 application payload
for Mode 09 PID 04. Pass the positive response bytes `49 04`, the number of
items, and exactly 16 bytes for each ID. The decoder accepts one to four IDs.
It checks for printable ASCII followed by optional NUL padding. Empty, blank or
all-zero IDs are rejected as placeholders.

`obd_calids_match` compares two decoded lists. The count, order, case and padding
must all match. A CVN is unnecessary for this comparison.

The caller supplies an already reassembled payload from a single ECU. Adapter
commands and matching the result to configured measurements are separate from
the decoder.

Run `make -C tests/host` to exercise the decoder with synthetic responses.
