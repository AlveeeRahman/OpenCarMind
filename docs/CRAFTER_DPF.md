# Experimental Crafter 2.5 TDI engine and DPF measuring groups

This offline tool decodes selected measuring-group cells for the Bosch
EDC16CP34 software variant 074906032BA/5176. The mappings and scales are
candidates from static analysis. Volkswagen's Crafter 2006 maintenance guide
(December 2014, printed p. 45) identifies group 68 as the ash-mass measuring
block.

The tool runs only when invoked with a group number and payload. The firmware
does not load or run it. It makes no vehicle requests and does not change
polling, fuel calculations, the learner or vehicle control.

## Candidate groups

| Decimal group | Candidate fields |
| --- | --- |
| 1 | RPM, injection request, rail pressure, coolant, air mass, intake and boost pressures, accelerator |
| 3 | RPM, requested and actual air mass, EGR control ratio |
| 4 | RPM, injection timing and energization time, rail pressure, injection request, coolant |
| 7 | Fuel, oil, intake air and coolant temperatures |
| 8 | RPM and torque requests/limits |
| 11 | RPM, boost target and measured pressure, boost control ratio |
| 15 | RPM, modeled internal torque, ECU-calculated fuel rate, driver torque request |
| 22 | RPM and rail pressure target/peak |
| 24 | RPM, ambient, intake and boost pressures |
| 27 | Vehicle speed |
| 41, 46 | Throttle valve control ratio |
| 67 | Exhaust temperatures, differential pressure and offset, RPM, injection request, speed, coolant |
| 68 | Maximum soot-load ratio, ash mass, learned ash ratio |
| 69, 70 | Raw thermal-control and counter state |
| 73 | DPF fuel accumulator, distance and time since regeneration, soot ratio |
| 75 | Exhaust temperatures and soot ratio |

Groups 3, 7, 27, 41 and 46 have static definitions only. The other 13
group layouts have been read in a separate stationary Crafter bench experiment;
this does not verify each conversion or establish a production polling path.

## Decode recorded cells

Use only a recorded payload whose group identity and cell boundaries were
established independently. For normalized input, remove the diagnostic
framing. The input must consist of four or eight three-byte cells.

~~~sh
python3 tools/crafter_dpf_group.py 68 "17657F 080A50 250000 250000"
~~~

The example is synthetic. The decoder checks the format and parameter bytes
for mapped cells and returns intervals rather than invented exact values.
The synthetic ash byte 0x50 corresponds to 80.0–80.9 g in the candidate
conversion. A clipped bound is unknown, and unavailable values are not zero.

For a complete reassembled application reply, use the stricter mode. It
requires the matching positive service and group, eight three-byte cells and
the expected format/parameter or unavailable placeholder in every position.

~~~sh
python3 tools/crafter_dpf_group.py 68 "6144 17657F 080A50 176530 250000 250000 250000 250000 250000" --response
~~~

Both examples use synthetic data. The tool rejects negative, truncated,
mismatched and malformed complete replies. It does not interpret a local
identifier as a service-22 identifier or perform transport reassembly.

## Interpretation limits

- The soot ratio is not soot mass in grams. Coarse distance/time counters and
  thermal-control flags do not prove active regeneration or its completion.
- The fuel rate is an ECU-calculated candidate, not independent fuel metering.
- Coolant, fuel, oil and intake temperatures use an affine engineering
  conversion after the integer inverse. Exhaust temperature display
  candidates retain their separate, unverified scale.
- Throttle and EGR control ratios are not measured valve positions.
- A zero speed code represents an interval of 0–0.99 km/h and does not prove
  stationarity. Unknown and unmapped fields remain separate.
- The decoder always reports vehicle validation as false. Verify identity,
  units, scaling and timing independently before using any candidate live.

The tests use synthetic cells, exact format checks and exhaustive inverse
checks over wire codes. No ECU images, OEM reference files or personal
vehicle logs are included.
