# Experimental Crafter 2.5 TDI CAN replay

This tool decodes selected frames from one Bosch EDC16CP34 software variant. It
reads saved candump logs from standard input. Running the command is the only
way to enable this decoder. The firmware does not build it. The fields and scales
come from static analysis and still need vehicle validation.

| CAN ID | Data bytes (zero-based) | Candidate reading |
| --- | --- | --- |
| 0x308 | 1–2 | Big-endian engine speed in RPM. Values above 12,000 are unavailable. |
| 0x312 | 0–1, 2–3, 4–5, 6–7 | Torque and three limits. The low 13 bits encode the value at 0.25 Nm per count, with an offset of −500 Nm. The ceiling and reserved code are unavailable. |
| 0x608 | 5–6 | Fuel rate in L/h, from the exact integer fuel-word mapping. Clipped or unmapped words are unavailable. |
| 0x608 | 7 | Candidate DPF text-warning and heater-request bits. These cannot establish an active regeneration. |

Build the decoder and run it against a saved log, selecting one recorded interface.

~~~sh
cc -std=c11 -O2 -Wall -Wextra -Itools tools/crafter_can_replay.c tools/crafter_can.c -o /tmp/crafter_can_replay
/tmp/crafter_can_replay can0 < capture.log > decoded.csv
~~~

The CSV contains one row per recognized frame, with its raw data and timestamp.
Empty fields indicate missing values. Malformed records and decreasing timestamps
for a frame type cause a nonzero exit status. Other interfaces, extended frames,
CAN FD and remote frames are skipped.

The tests use synthetic logs and cover every possible 16-bit fuel word.
