# Changelog

## 2.6.0 (draft, not released)

Release candidate for both boards, on the `release/2.6` branch: 2.6.0 for the ESP32-S3 and OpenCarMind EdgeOS 2.6.0 for the ESP-Mosaico. Not tagged and not on `main` until it has been tested in a car.

### Both boards

- **US and UK gallons** (issue #56). The units come from the Wi-Fi access point's country code: US, PR, GU, VI, AS and MP give miles and US mpg (3.785 L), GB gives miles and "MPG (UK)" (4.546 L). With no country, the time zone `GMT0BST` gives UK units. `"units"` in `config.json` always wins. The screens and the event log name the gallon.
- **Read-only by construction.** Every request to the car passes one gate: OBD services 01, 02, 03, 06, 07, 09, 0A, 21 and 22 and a fixed list of adapter commands. Anything else is refused before it reaches the adapter. Custom PIDs that would read the VIN, the ECU's name or serial number, or its programming and workshop records (Mode 09 PIDs 02 and 0D; UDS identifiers F18B, F18C, F190, F198, F199, F19D) are refused.
- **The VIN stays on the board.** Session files carry the model year (from VIN character 10) in place of the VIN, and the log line names only the maker code.
- **A random board ID** replaces the chip's MAC address in session files and in the desktop link. The desktop app sees an updated board once.
- **Faster polling on CAN cars**: up to six PIDs per request (SAE J1979), with each PID's length learnt at the start of the drive. A reply that does not split cleanly falls back to one PID per request; three such replies turn batching off for the rest of the drive.
- **RAM governor**: when free internal RAM or its largest block runs low, the board postpones the protocol and computer search started from the screen, and skips that Wi-Fi clock round, instead of failing them.
- **Wi-Fi for the clock only, and quieter**: the scan listens for beacons and sends no probe requests, the time request carries no User-Agent, and the link drops as soon as the time is set.
- **No false fault codes.** When more than one computer answers "no codes" to Mode 03, 07 or 0A, each answer is now read on its own: a count of 0, an empty reply and 00 00 padding give no codes, the mode byte (43, 47, 4A) is never read as a code, and a code reported by two computers is listed once. Before, two "no codes" answers were read as C0300, C0700 and C0A00 and the Faults app showed them.
- **Engine-only replies when the engine answers broadcast only.** Some engines answer the broadcast address (7DF) but never their own (7E0). The poll then stays on 7DF and the adapter shows only the engine's replies (ELM327 `AT CRA`, checked with the engine's 0100 list and 010C, removed again for fault codes and for custom PIDs with their own header). Before, the board read whichever computer answered first, so the supported-PID list and values could come from the wrong computer. The session JSON's `poll_ecu` gains `rx_filter`.
- **Only what the features need.** PIDs without a decoder are no longer polled or written to a `.raw` file (`OBD_RAW_EVERY_PASSES` is gone), and the pattern layer no longer writes a `.pat` file; its windows still feed the model and `patterns.json` is kept.
- **USB door**: while a paired desktop works the door, the board's logs drop to warnings so no log line lands inside a long reply; normal logging returns 30 s after the last door command.

### ESP32-S3 board

- **Learning unchanged from 2.5.** CarMind R.E.V stays 6e6d698c44c5 and learns as in 2.5.x: its fuel estimate and airflow constant, plus the tank size and the fill-up calibration with either model. A learned state saved by 2.5.x keeps loading. REV-SeOL is not part of the S3 build.
- Screen updates on a fixed cadence: class every 5 s, estimates every 2 s.
- The info page shows the model year instead of the VIN.
- Internal RAM: DIRAM free 87,514 bytes (`main`: 87,786). App image 3,174,976 bytes (`main`: 3,170,512). Battery, brake and Health features are not built for the S3.

### ESP-Mosaico (ESP32-S31), OpenCarMind EdgeOS 2.6.0

- **REV-SeOL: R.E.V and E.V keep learning your car.** The Edge-SeOL learner runs on the loaded model's `z` output and adapts the class, torque and fuel answers to the car in use, with no labels from a person. R.E.V is bdcf1bb83f01 and E.V is 4d63101baeda, both with `z`. One saved state per car and per model, named by a hash of the VIN, saved every 5 minutes, at the end of a drive and at power-off. **The Edge-SeOL learning model ships as a compiled library for now and will be published and open sourced soon.** Everything else stays MIT source. At start-up the board checks that the library and its header agree, and says so if they do not.
- **One event per drive when the learner is not running**, with the model and the reason (no `z` output, safe mode, car not identified), so a drive without learning is visible in the event log.
- **Cars without a VIN**: the learned state is keyed on a hash of the calibration ID and CVN (Mode 09 PIDs 04 and 06). Older engines without a CVN can opt in to a key from the calibration ID, the protocol and the supported PIDs (`"legacy_calid": true` in `config.json`, or `CONFIG_OCM_LEGACY_CALID`). A car that cannot be identified drives with the generic models and no per-car learning, so two cars without a VIN never share a learned state.
- **13 apps, was 17.** A new Powertrain app shows engine and fuel together (economy, fuel rate, trip fuel, torque, rpm, coolant) in place of Fuel, Trip and Engine. The AI app covers R.E.V and E.V in place of their two apps; its AI SEES and AI ESTIMATES cards sit in a left column. The Learning app shows what REV-SeOL learns on each model in this car (learners and lessons, driving style, fuel rate, engine torque), beside the air constant and the fuel tank.
- **Drive is the main window**: a live page one swipe right of Home, outside the app grid. The grid pages are titled Learning and live, Car and safety, and Board and settings.
- **Home bar**: a pill at the bottom edge of every app page. Drag it up, or flick up, to go home; a short drag springs back. It replaces the swipe down anywhere on the page, which a list scroll could trigger by accident.
- **Brakes**: pad wear since the last recorded pad change, from the drive's own speed trace, with a Record pad change button and a GOOD, CHECK SOON or REPLACE SOON word; until two changes are recorded it is an estimate and the page says so. Pad wear is orange and brake pressure light blue.
- **Battery health** from full swings only, against the cell's measured 76 mAh, with the nominal saved beside it; health is capped at 100 % on screen.
- **Settings**: a new Clear health notifications entry; the Home apps order moved to the end of the list.
- **Smart swipe learns all the time and is on by default.** The swipe learner (the ELM card on the AI page) learns from every launcher swipe. Once it has learned 30 it is used, unless Settings > Smart swipe is set to Off; switched off, it keeps learning. It no longer waits for the A/B verdict, which had switched it off for good on some boards. The ELM card shows LEARNING (with the count to 30), ON or OFF from the learner's own numbers, and Settings shows the lift-to-settled p95 with and without it. The model is saved every 16 swipes (was 32) and kept across updates. The page still follows the finger 1:1. The Smart UI prefetch keeps its A/B test.
- **Look and motion**: icons are now Lucide v1.66.0 (ISC; see THIRD_PARTY_NOTICES.md); status words sit on a tinted fill instead of an outline; bars glide to a new reading (not while the board is slowing the screen) and pressed controls shrink by 1 px.
- The economy tile follows the units: mpg (US or UK) where those are chosen.
- **ML CSV without research columns**: the 19 REV-SeOL columns (the frozen model's `rev_*` shadow values and the learner's `seol_*` state) are no longer written. The file and its other columns stay.
- **Battery log off**: the `bNNNNNN.csv` battery log, kept for training data, is off by default (`CONFIG_OCM_BAT_LOG`). Battery health and the battery screens do not use it.
- **Drive CSV per car**: a column whose PID the car does not report is left out of that drive's header; the session JSON lists the omitted columns (`csv_columns_omitted`). The S3 keeps the full header.
- **Wi-Fi privacy**: besides the passive scan, each clock round uses a random MAC and no host name, and a Forget asked during a round waits until the radio is free.
- Internal RAM: DIRAM free 302,210 bytes (EdgeOS 2.1.0 on `main`: 304,706). App image 4,916,464 bytes (`main`: 4,858,944).

### Not in 2.6.0

- **Diesel**: diesel engines connect and log as before, but the fuel figure from airflow is not validated for diesel. Thanks to linkki79-pixel for the diesel report and pull request (#58, #59); that work is being reviewed for a later release.

## 2.5.1b

Beta for the ESP32-S3, built from `main`: every change on `main` since the 2.5.1 release for the S3. The 2.5.1 release stays the tested S3 download. OpenCarMind EdgeOS for the ESP-Mosaico is built from the same `main`; its releases have their own entries below.

A new brand, a screen made for the LCD, and a visible power-off.

- **Connects on its own when a car is awkward**: on cars where several computers answer at once (engine and transmission, hybrid systems), the logger now picks the engine (7E8, or 18DAF110 on 29-bit CAN), checks that it answers RPM on its own address and polls it directly, so the supported-PID list and every reading come from the engine. With no engine data for a minute it searches by itself: every protocol, each computer on its own address, RPM on each, and keeps the one that works (once per connection; read-only, nothing is written to the car or the adapter). A BOOT double-click starts the same search at any time, or shows the link when it is working. With no adapter in range it lifts the saved-adapter lock for 90 s so a different adapter can be found; only devices that look like OBD adapters are tried. The result is on screen and in the session file (`search`, `poll_ecu`).
- The LED and CPU-monitor tasks keep their stacks in PSRAM, leaving internal RAM for Bluetooth, Wi-Fi and the search; a task that cannot start is now reported instead of failing silently.
- Page 1 labels the coolant CAR TEMP and page 5 labels the chip's own temperature SYS TEMP.
- Page 5 MIPS tile says which core is which: SYS (Bluetooth, Wi-Fi clock, display) and AI (car data, the model, the learner). The CPU monitor now releases on a fixed one-second period. The JOBS line shows the job load as SYS/AI in the same order, instead of "core load".
- Light theme reworked for the LCD: pure white view with tiles drawn by their borders, brand navy text, a light blue accent, warm oranges in place of dark browns, a coral power bar, and vivid section colours on page 5. The Mosaico concept shows its three screens in the dark, light and dark themes.
- **Brand**: a new night-drive palette (navy, warm ink, cobalt, amber) across the README, the website, the desktop app and its icons, and a sharper vector logo. Banner chips now read ESP32-S3, Bluetooth LE, TinyML, Desktop app and Active Learning.
- **Screen colours for a backlit LCD**: the dark theme is pure black, because any tint in the background glows through the backlight. Text is 4.5:1 or more on every background in both themes. Page 5 gives each of its seven sections its own colour (classifier orange, estimator red), checked for normal and colour-blind vision.
- **Power-off you can see**: holding BOOT shows "Turning off" while the drive is saved, then "Off, safe to unplug". The backlight fades and the LED stays dark in deep sleep.
- **Page 1**: CPU (both cores, out of 100 %) and estimated power, each as a name, a bar and a value. The connection and MIL line moved to the Faults page. Coolant temperature shows in °F where the units are US.
- **Page 5**: instructions per second on each core from the chip's hardware counters, PSRAM used out of total, the chip's own temperature (°C or °F), uptime.
- **Page 3**: the pattern line sits above the page dots.
- **New boards start on CarMind R.E.V** when the firmware carries it. A board that already chose a model keeps it.
- **Supply chain**: CodeQL, a fuzz harness over the input parsers, Dependabot, hash-pinned test dependencies and release provenance.
- **USB door opens only with a code from the desktop tools**: HELLO now answers with a random challenge and nothing else (no firmware version, board id or pairing state). The door's code is the HMAC-SHA256 of that challenge keyed with the paired app's token, which only the desktop tools hold; the board then says who it is. The 6-digit code on the board's screen now only pairs a new computer: after it, PAIR is the one command accepted.
- **USB door**: unbiased pairing codes. The desktop app explains an expired session and can restart the board.
- **Desktop app**: says new boards start on R.E.V, and shows the running model's mark.
- **Report image**: `ghcr.io/alveeerahman/opencarmind-report` serves the SD card's drives as the HTML report (`dashboard/Dockerfile`).
- **Fix: the switch to the light theme reset the board.** Re-colouring every screen created a new LVGL style on every object and part, which emptied LVGL's 64 KB pool and halted in its allocation check until the task watchdog fired 30 s later. The walk now re-colours only what each object set itself, with one style refresh per screen: 27 ms, no allocation. It had been in the firmware since 2.0.1 but only runs once the board knows the time of day.
- **Top bar clock**: 1 px more letter spacing, so the digits of the faux-bold time no longer run together.
- **Fixes**: the status LED no longer drops a frame when the button and the LED task update it at once ("RMT transaction is busy"). The boot log no longer lists the saved Wi-Fi networks. The model self-test log says plainly when the board differs from the PC simulation.
- **Figures**: the seven workflow figures were redrawn with straight connectors and larger text, the three README GIFs re-rendered with the brand fonts, and the screen mock-ups and the Mosaico concept updated to the new colours.
- **Model marks**: small variants for figures, tags and GIFs, and figures rendered at 3x, so the marks stay sharp when zoomed.

## OpenCarMind EdgeOS 2.1.0 (ESP-Mosaico)

For the ESP-Mosaico (ESP32-S31) only; the ESP32-S3 image is unchanged and stays on 2.5.1. Built from `main` at 1053f9d. Image: [EdgeOS 2.1.0 release](https://github.com/AlveeeRahman/OpenCarMind/releases/tag/edgeos-2.1.0). Manual: [docs/manual/edgeos-2.1.0.md](docs/manual/edgeos-2.1.0.md).

- **Health app**: a new app after Board with three pages (Battery, Guard, AI). Each opens with one card in plain words: a colour, a word (Good, Learning, Check soon, Act now), what is wrong, what it means and what to do. The header counts the open issues, the Health icon gets a dot, and a banner with Open Health appears when a new issue starts. While you drive, amber issues are only listed. Read-only; the one button is Clear block.
- **Battery charge and health** (built, being checked on the board): the charge from a filter on a cell model, and the health from a full count or from the shape of a deep charge. It learns your cell from its first 10 deep charges.
- **Battery fault check** (built, being checked on the board): a small autoencoder learns your cell's normal over 24 hours, then names what looks unusual. It never switches anything off.
- **Network guard** (built, being checked on the board): learns for two hours after a start, then blocks Bluetooth advert floods, address rotation, Wi-Fi beacon floods and deauth bursts. A block never cuts the car link, never pairs and never changes the clock. Settings > Network guard turns blocking off.
- **AI services**: share one worker below the screen and the models and are admitted by response-time analysis. The admission self-test takes the fastest of five runs. When deadlines slip, the AI services slow down first.
- **Fixes**: the guard no longer scores the first Wi-Fi scan after a start; Health compares response time with the deadline, not with a CPU budget; the battery at rest reads "resting, 0 mA"; the ladder's message and two labels fit their boxes.
- **Checked on the board** (build 81017a5): boot health good at 68.8 s, the AI services admitted on core 1 (5.00 ms against a 1,000 ms deadline), a 10-minute soak with no restart and no missed AI deadline in 1,181 runs, internal RAM never below 78,003 B. Not yet checked: pairing your own adapter, a real drive, the battery unplugged, the guard in a busy car park, the health model and the fault check after their warm-ups.

## OpenCarMind EdgeOS 2.0.0 (ESP-Mosaico)

The ESP-Mosaico firmware (called mossREV up to 1.2.0) with a small operating-system layer on FreeRTOS. Not published as a release download; 2.1.0 replaces it. Manual: [docs/manual/edgeos-2.0.0.md](docs/manual/edgeos-2.0.0.md).

- Everything in mossREV 1.2.0: 16 touch apps, light and dark themes, an alarm banner, CarMind R.E.V (the default) and E.V on the board, drive logs on the 128 MB NAND, Wi-Fi joined on the screen for the clock only, the desktop app over USB.
- **OS layer**: a boot health check about 65 s after a start (good, degraded or bad), Wi-Fi held until the board is healthy, runlevels that refuse a model switch, the clock and a format during a drive, model admission by response-time analysis, a degradation ladder, battery protection, and one reset path that saves the logs first.
- **Pairing safety**: a new adapter is offered only at -70 dBm or better and saved only after you say yes; driving starts only once the car's computer answers.
- Board check on 4aeff43: boot, health good and bad, Wi-Fi hold, admission, runlevels, the ladder, battery protection at lowered test limits, internal RAM above 60 KB in all 9 phases and a 10-minute soak with 0 restarts.

## 2.5.1

CarMind R.E.V, corrected and harder to break. The model name stays CarMind R.E.V.

- **CarMind R.E.V, corrected classifier head** (`6e6d698c44c5`, replaces `f70bdcd3151b`): R.E.V no longer calls steady cruising with the throttle open "braking". On two held-out drives of my car, cruising 10.7 % → 87.5 % right and all labelled windows 78.3 % → 95.1 %; on the public KIA test set accuracy 88.9 % → 87.1 %. Only the classifier head changed (126 bytes), so learned fuel, airflow and tank state carry over. See "Looking inside R.E.V with explainable AI" in the README.
- **Outlier-robust fuel learner**: Huber weights on a running error scale, pairs with an error over 10 times that scale dropped, labels above 120 L/h ignored (also by the source picker), refits judged with the Huber loss. With 1 % implausible labels on 31 public test cars, fuel R² with the airflow hidden stays 0.867 (2.5.0: 0.696). Learned state from 2.5.0 loads unchanged. REV-STATUS reports `rejected=`.
- **Checked against meta-learning**: ANIL and Meta-SGD (learn2learn) on the same frozen trunk scored 0.778 and 0.197 on clean labels, so the closed-form learner stays.
- `tools/gen_ml_params.py`: the learned-state id can name an earlier model through `prior_sha256` in `export.json`, for model changes that keep the trunk and the estimate head.

## 2.5.0

Two on-board models, chosen in the desktop app: CarMind E.V (fixed, the default) and CarMind R.E.V, the first model that keeps learning in your car.

- **CarMind R.E.V** (19,815 parameters, 65,648 bytes, `f70bdcd3151b`, about 2.9 ms per run): learns your car's fuel use on the board with a fuel read-out that is refit while you drive and goes live only when it beats the current one on held-back rows, plus an airflow constant for cars that lose MAF. Page 5 shows the learned fuel rate. Switch models on the desktop app's Board page while parked; the choice is kept after a restart.
- **Engine torque from physics** (both models, shown by R.E.V): fuel energy flow over engine speed minus friction, sized to your engine through the learned airflow constant; uses the car's own torque PIDs (0x62, 0x63) when it reports them. Amber, "idle" when stopped. New CSV columns `torque_nm`, `torque_src`.
- **Fuel tank learner** (both models): learns the tank size from the fuel level against the fuel counted; shows litres left and range on the details page once it is sure, and suggests fill-ups it sees. New CSV columns `tank_left_l`, `tank_range_km`; state in `/sdcard/obd/rev_tank.bin`.
- **Fill-up calibration** (both models): fill-ups typed on the app's new Fuel page give one correction factor for every fuel figure (tank to tank, limited to 0.7 to 1.4). New CSV columns `fuel_lph_raw`, `fuel_cal`, `trip_fuel_raw_l`.
- **Wi-Fi only sets the clock**: one HTTPS request to one time server, its certificate checked against trusted roots and its name; the default is `www.google.com` and the desktop app sets your own (`time_host`). SNTP is gone, and the board listens on no port. Session JSON `clock` is now `https`.
- **Wi-Fi upload to the desktop app is off** while it is reworked to avoid head-of-line blocking; import drives over the USB cable. Pairing still protects the USB commands.
- Page 5: "Learning" job, the time since the model's last answer beside AI ESTIMATES, brake "holding" while stopped, fuel rate in L/h or gal/h with the display units. A model switch clears the last answer, and is refused while a drive is starting or running.
- Fix: a PID that stopped answering kept its last value, marked valid, until the drive ended. Fields now count as missing after 3 poll cycles (at least 4 s), or 3 rounds of the slow list (at least 10 s), and the CSV leaves them empty.
- Fix: a MAF reading of 0xFFFF (655.35 g/s, a sensor fault) is ignored everywhere, including by the airflow learner.
- Fix: R.E.V's learned-state file is read by its own task, not at start-up, which overflowed the main task's stack.
- Version 2.5.0 for the firmware and the desktop app. Host tests: 524 checks.
- README: two models, what R.E.V learns and what stays fixed, how the models are made, limitations and future work, larger workflow figures, an ESP-Mosaico concept with R.E.V.

Known limits: R.E.V is in its first drives; torque is an estimate checked on one public car and reads high at a standstill; the tank needs about 10 L of driving before it shows anything; the Wi-Fi clock has not yet been checked on a board.

## 2.4.0

- CarMind E.V (`dfa9af416dfb`, 89,152 bytes), a new on-board model that holds up better on cars it has not seen. About 3.5 ms per run. Scores are in `docs/MODEL.md`.
- Fixes from a code review, with no change to the model, the scheduler's default behaviour, the OBD polling or the log format:
  - Diesel fuel use from MAF accepts the lean commanded ratios diesels run at (up to 8). It read about 3x high before.
  - A fuel-cut reading of PID 0x44, which is polled slowly, no longer zeroes the fuel rate once the throttle opens again.
  - Fuel and economy start fresh with each drive, and the previous drive's model fuel estimate is no longer borrowed.
  - The amber "estimate" colour is cleared when a value stops being an estimate.
  - Unit captions are redrawn only when the units change.
  - The units event no longer prints the country code when the time zone decided.
  - The 10 s model stall rule applies only when the model runs every second.
  - Host tests: 321 checks.
- The desktop app shows fuel as unknown, not 0 L, for a drive where the car gave no fuel source.
- The events screen names the model "ML Model - CarMind E.V". Its hash stays in the serial log and in every `.ml.csv` row.
- Repository: removed six screen renders no page used and five desktop design mockups of screens the app does not have. `ml/onboard/export.json` lists the architecture only. `.gitignore` covers those renders and assistant, scratch and editor files.
- Architecture proposals: a new issue template. We train what you send on the same data and splits and post the scores.
- Figures for the inference path updated. The old model's bench summary (`ml/onboard/bench_summary.json`) is removed.
- Field check: the author drove the board with the new features (the drive ending when the engine stops, the BOOT power-off, fuel economy, units) and the 10 s model, and reported every feature working.

- Fuel economy: the first screen's LOAD tile now shows the drive's economy in km/L, or mpg in the US and the UK (LOAD moved to page 3, replacing BARO). The fuel rate comes from PID 0x5E when the car has it, else from MAF with the commanded equivalence ratio (PID 0x44, where 0 means decel fuel cut), else from the on-board model's estimate, shown in amber. New CSV columns `fuel_lph_calc`, `fuel_src`, `trip_km`, `trip_fuel_l` (`main/econ.c`, host-tested).
- Units: metric by default. On the first Wi-Fi connection the access point's country code (802.11d) sets miles and mpg for the US and the UK, once, stored in NVS (`main/units.c`). A UK time zone is the fallback. Tested on the board with a US access point: it switched to miles and mpg and kept them after a reboot. `units` in `config.json` (`metric`, `us`, `uk`, `auto`) overrides it. Speed, odometer and MIL distance follow the units on screen, and the session JSON records them.
- Desktop app: fuel used and economy per drive in each drive's units, an average-economy card, and a table of every value the car reported in a drive (columns the car never filled are left out).
- Scheduler: the model job's stall limit is one 10 s label window instead of three 1 s periods, which the car's own row gaps (up to 3.6 s) could trip.

- A drive ends when the ECU stops answering for 15 s (before: 11 failed poll cycles, about 2.5 minutes on a real car). The session is saved and closed, the model stops expecting rows, and the board leaves DRIVE, so the power line turns green and the USB door and the Wi-Fi upload work again. An adapter left powered with the ignition off no longer keeps the board in "Not safe: logging". If the ECU answers again without a reboot, a new session starts.
- Power-off with BOOT: logging stops as soon as the hold reaches 2 s. On release the board waits for the drive to be saved and closed, then sleeps. Holding on to 8 s (forget adapter) resumes logging.
- DRIVE now means connecting to the adapter or logging rows. Waiting for a quiet ECU counts as parked.

## 2.3.0

- Wider adapter support (`main/adapter_match.c`, `main/obd_ble.c`), merged from what BetterDriver, SwiftOBD2, ha-obd-ble, EdiabasLib, LTSupportAutomotive and python-OBD do. Known layouts now include Vgate vLinker (E7810A71/BEF8D6C9) and Deep OBD (FFE1/FFE2). The serial line is picked by property and may use indicate. Adverts match by name words anywhere in the name and by the FFF0, 18F0, BEEF and Vgate services. The strongest candidate in a 1.5 s window wins.
- Pairing on demand: when an adapter refuses an unencrypted subscribe, the board pairs with Just Works and bonds, then retries once with the fixed PIN 123456 (OBDLink CX). Forgetting the adapter also clears the bonds.
- The adapter address is saved only after it answers `ATZ`. A device with no serial line, or one that never answers, is skipped for 10 minutes. Before this, the first matching device was saved even if it was not an adapter.
- Writes are cut to the ATT MTU and wait for each acknowledgement. If automatic protocol search fails, each OBD-II protocol is tried in turn.
- `docs/ADAPTERS.md` lists adapters with radio, layout, status, a price snapshot and an Amazon link. The README has a compatibility table with a checked Amazon link per row.
- The board screen shows the short name "CarMind", with even spacing in the top bar and a bold clock. The project, the docs and the code keep the name OpenCarMind.
- README: the screens are shown four to a row, and a References section lists the published work behind the model and the scheduler.
- Page 3 shows live whether the power can be cut: green "Safe to turn off" only when car data has stopped for 5 s, everything is on the card and no upload is running, red with the reason otherwise (`main/power_state.c`, with a simulated drive in the host tests). The line used to stay the same between saves.

## 2.2.0

- Setup over USB, so the SD card stays in the board. An authenticated door on the USB cable (`main/usb_door.c`) takes the pairing, Wi-Fi networks, time zone and settings from the desktop app, and lets the app read the session files. The first pairing needs the 6-digit code the board shows on its screen, and later connections answer an HMAC challenge. Pairing through `receiver.json` on the card is gone.
- The desktop app does the setup: a Board page to pair, set Wi-Fi and settings, import drives over USB, and flash the firmware it carries with a bundled `esptool`, so no ESP-IDF install is needed.

## 2.1.0

Installers for the desktop app and the firmware images are attached to the GitHub release, with SHA-256 sums and build provenance.

- Wi-Fi upload to the desktop app (`main/uploader.c`): while parked and paired, the board sends new session data every 10 seconds over TLS pinned to the app's certificate, with a token. The desktop keeps the offsets, so an upload that is cut off resumes and nothing is stored twice. Tried on the board against a stand-in receiver.
- The clock keeps going through a power cut: every save writes the time to the card, the board resumes from it, shows it in amber, and Wi-Fi corrects it. Session JSON records the clock source.
- `timezone` in `config.json` sets local time for the clock and for the light theme (06:00 to 17:00 by default, dark the rest of the day). The desktop app fills it in from the computer. Before this, the hours were read in UTC.
- Desktop app for Windows, macOS and Linux: a receiver for the board's uploads and a Card and Wi-Fi page that writes `wifi.csv`, `config.json` and the pairing file to the SD card.
- mbedTLS uses PSRAM buffers sized per record, and heap poisoning stays off. With light poisoning on, the TLS handshake failed in PSA ECDH on the test board.
- `docs/FIELD_CHECKS.md` and a Field check issue template list the checks that need a car, with empty result tables.
- Input checks (`main/harden.c`): implausible SNTP times are refused, Wi-Fi entries are validated, over-long `wifi.csv` lines are dropped whole, NaN and infinite model inputs become missing samples, and `config.json` `rev` is range-checked. Protected management frames are used when offered.
- `SECURITY.md` lists the known limits and the optional permanent hardening steps.
- Adapter search matches a list of common Bluetooth LE adapter names (`OBD_BLE_NAME_PREFIXES`) instead of one prefix. Only the LELink has been tested.
- `OBD_RAW_EVERY_PASSES` sets how often PIDs without a decoder are logged raw (default unchanged at 10).

## 2.0.1

First public release.

- Firmware for the Waveshare ESP32-S3-LCD-1.47B: reads every Mode 01 field the car reports over a Bluetooth LE ELM327-style adapter, ranks trouble codes, and saves sessions to the SD card at least every 10 seconds, with a "Safe to turn off" event on page 3.
- On-board model (hash `85d63ec33020`) that classifies the manoeuvre and estimates brake pressure, flywheel torque and fuel rate. The window is cut when each OBD row arrives.
- Soft real-time scheduler with deadlines, a task watchdog and a safe mode after repeated resets.
- Optional Wi-Fi clock sync (`OCM_WIFI_CLOCK_SYNC`) and settings from `/obd/config.json` on the card.
- Dark and light themes, switched by time of day or fixed in `config.json`.
- Dashboard: `tools/ocm_report.py` builds local reports from the card, and `dashboard/` runs them next to Dashy.
- CI, a release workflow and an OpenSSF Scorecard workflow.
