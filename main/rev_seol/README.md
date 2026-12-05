# REV-SeOL library

REV-SeOL is the learner that runs on the ESP-Mosaico (OpenCarMind EdgeOS 2.6.0) on top of CarMind R.E.V and E.V. It keeps teaching itself the manoeuvre, torque and fuel answers for the car in use while you drive. No person labels anything.

The ESP32-S3 board does not use it. The S3 keeps the in-car learning of 2.5: R.E.V's fuel head and airflow constant, the tank size and the fill-up calibration.

**The Edge-SeOL learning model ships as a compiled library for now and will be published and open sourced soon.** Everything else in OpenCarMind stays source code under the MIT license.

What is here:

| Path | What it is |
|---|---|
| `include/rev_seol.h` | The whole interface: the calls the firmware makes and the two structs it reads |
| `lib/esp32s31/librev_seol.a` | The learner built for the ESP-Mosaico (ESP32-S31), with R.E.V bdcf1bb83f01's parameters |

The S31 build links it through ESP-IDF's `add_prebuilt_library` (`main/CMakeLists.txt`) when `CONFIG_CARMIND_REV_AOL` is on, which is the default there. The option exists only for the ESP32-S31. Turn it off in `idf.py menuconfig` to build without the library: R.E.V and E.V then run frozen, as in EdgeOS 2.1.0.

How the firmware uses it:

- Teachers: a rule-based judge from speed and throttle, time, the MAF or fuel-rate reading when the car has one, and the measured or physics torque. Brake pressure is never learned.
- One state file per car in the board's flash, named by a hash of the VIN. The VIN itself is never written. A car without a VIN is keyed on a hash of its calibration ID and CVN (Mode 09 PIDs 04 and 06, `main/car_id.c`); with `CONFIG_OCM_LEGACY_CALID` or `"legacy_calid": true` in `config.json`, an older engine without a CVN is keyed on its calibration ID, protocol and supported PIDs. A car with no key gets no per-car learning: the drive runs with the generic models.
- The state is saved at the end of each drive, every 5 minutes and at power-off.
- At start-up the firmware compares the library's struct sizes with the header (`rsl_abi()` against `REV_SEOL_ABI`). If they differ, the learner stays off and the board says so in its event log.
- If a drive runs without the learner (a model without the `z` output, safe mode, a car it cannot identify), the board writes one event per drive: `REV-SeOL not learning on <model> <version>: <reason>`.

The library is built with the same compiler flags as the rest of the firmware (ESP-IDF 6.1), with debug information stripped. If you change ESP-IDF's major version or the R.E.V model files, the library has to be rebuilt by the maintainers.
