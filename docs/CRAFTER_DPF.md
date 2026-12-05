# Experimental Crafter 2.5 TDI DPF measuring groups

This offline tool decodes selected measuring-group cells from one software variant
of the Bosch EDC16CP34. The mappings come from static analysis and still need
verification on a vehicle. Volkswagen's Crafter 2006 maintenance guide
(December 2014, printed p. 45) identifies group 68 as the ash-mass measuring block.

The tool runs only when invoked with a group number and payload. The firmware
does not load or run it. The caller supplies payloads whose group number and
cell boundaries were established independently.

| Group (decimal) | Cell | Candidate signal | Format/parameter (hex) | Nominal quantization |
| --- | ---: | --- | --- | --- |
| 67 | 3 | Differential pressure | 71 FF | 2.5 hPa |
| 68 | 1 | Maximum soot-load ratio | 17 65 | 100/255 percentage points |
| 68 | 2 | Ash mass | 08 0A | 1 g |
| 73 | 2 | Distance since regeneration | 5C 0A | 10 km |
| 73 | 3 | Time since regeneration | 08 78 | 10000/14 s (about 11.9 min) |
| 73 | 4 | Maximum soot-load ratio | 17 65 | 100/255 percentage points |
| 75 | 3 | Maximum soot-load ratio | 17 65 | 100/255 percentage points |

The maximum soot-load ratio is not a soot mass in grams. The distance and time candidates are coarse counters. In particular, they are not enough to determine the exact end time of a regeneration. Neither these values nor a DPF warning flag establish whether active regeneration is happening.

## Decode normalized recorded cells

Use only a recorded payload whose group identity and cell boundaries were established independently. Remove the service identifier, diagnostic identifier and other framing before calling this tool. The input must consist of four or eight three-byte cells; the tool interprets only the listed fields in the first four cells. Other fields remain raw. It does not infer a group from bytes or assume that a measuring group number equals a service-22 identifier.

~~~sh
python3 tools/crafter_dpf_group.py 68 "17657F 080A50 250000 250000"
~~~

The example is synthetic. The decoder checks the format and parameter bytes and returns the interval of possible physical values, not an exact measurement. The synthetic ash byte 0x50 corresponds to 80.0–80.9 g in the candidate conversion. Code 255 is clipped at the upper end; the upper bound is left unknown. Code zero may be clipped at the lower end. A 25 00 00 placeholder is reported as unavailable. A mismatched format is rejected rather than guessed. Intervals assume the normal, non-overflowing encoder range and the physical factors inferred from the reference measurements.

Verify the mappings and scales against independent diagnostic readings for the software variant under test.
