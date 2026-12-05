# OpenCarMind EdgeOS 2.1.0 on the ESP-Mosaico

OpenCarMind EdgeOS is the build of OpenCarMind for Espressif's ESP-Mosaico board. The current version is 2.1.0, which adds the Health app and its AI services to 2.0.0. Its image is on the [EdgeOS 2.1.0 release](https://github.com/AlveeeRahman/OpenCarMind/releases/tag/edgeos-2.1.0). Up to version 1.2.0 it was called mossREV. Ubiquiti's EdgeOS router software is unrelated. It comes from the same source tree as the ESP32-S3 version and does the same job: it reads your car over a Bluetooth OBD-II adapter, logs every drive, and runs a small neural network on the chip. The Mosaico adds a 480 x 480 touch screen, more memory and a 128 MB store for the drive logs.

The OS layer does not change the S3 build. The pairing change merged after the board check is behind `CONFIG_OBD_BLE_PAIR_CONFIRM`, on for the Mosaico and off for the S3 by default, so the S3 image stays the tested one. For the Waveshare ESP32-S3 board, keep using the S3 releases and the main [README](../README.md).

This guide is for building, flashing and checking the board. The [user manual](manual/edgeos-2.1.0.md) explains every screen and message for a driver ([2.0.0 manual](manual/edgeos-2.0.0.md)).

## Contents

1. [The hardware](#the-hardware)
2. [Flashing](#flashing)
3. [Using the desktop app with the Mosaico](#using-the-desktop-app-with-the-mosaico)
4. [The apps](#the-apps)
5. [The two models](#the-two-models)
6. [Smart swipe and Smart UI](#smart-swipe-and-smart-ui)
7. [Clock, brightness and theme](#clock-brightness-and-theme)
8. [Storage that survives resets](#storage-that-survives-resets)
9. [The 128 MB NAND](#the-128-mb-nand)
10. [Swiping between pages](#swiping-between-pages)
11. [The OS layer](#the-os-layer)
12. [Pairing safety](#pairing-safety)
13. [Known limits](#known-limits)
14. [Coming next](#coming-next)
15. [Licences](#licences)

## The hardware

| Part | On the ESP-Mosaico V1.2 |
|---|---|
| Chip | ESP32-S31 (ESP32-S31NRV16), dual core, run at 320 MHz |
| PSRAM | 32 MB in the package. The board's user guide says 16 MB. The chip reports 33,554,432 bytes (`esp_psram_get_size()`, measured on the board) |
| Flash | 16 MB NOR (GD25Q128): two 6 MB app slots, and 3.75 MB of FAT for the state files |
| Drive-log store | 128 MB SPI NAND (GD5F1GM7UEYIGR) on its own SPI bus, see [The 128 MB NAND](#the-128-mb-nand) |
| Screen | 2.16 inch CO5300 AMOLED, 480 x 480, over QSPI |
| Touch | CST9220 on I2C |
| Battery | a small cell with a BQ27220 fuel gauge |
| Radio | Wi-Fi and Bluetooth. OpenCarMind uses Bluetooth LE for the OBD adapter, as on the S3 |
| USB | one Type-C port, the S31's USB OTG port: console, the desktop app's USB door, and flashing |

There is no SD card slot. The drive logs live on the NAND, and the learned model state, the clock, the settings files and the Wi-Fi list live in the flash FAT.

**Unused pins.** At boot every GPIO the firmware does not use is put in a safe state: input and output off and no pull resistor, held (the strapping pins 37 to 40 are not held), and the speaker amplifier's enable (GPIO45) is driven low, so the amplifier stays off. The flash, USB, UART0 console and BOOT pins are never touched. This gives the same pin state at every boot. Its power saving is not measured.

## Flashing

You need the merged image `OpenCarMind-EdgeOS-2.1.0-ESP-Mosaico-ESP32-S31-merged.bin` from the [EdgeOS 2.1.0 release](https://github.com/AlveeeRahman/OpenCarMind/releases/tag/edgeos-2.1.0) (check it against `SHA256SUMS` there), a USB-C cable, Python with pyserial (`pip install pyserial`), and esptool 5.6.0 or later (`pip install "esptool>=5.6.0"`), the version this release was tested with.

**Before you flash, copy your drives off the board and expect to pair again.** The merged image starts at address 0x0 and covers the NVS partition (0x9000 to 0xF000). Flashing it erases the pairing with the desktop app, the saved Wi-Fi networks, the settings, the Smart swipe and Smart UI verdicts, the model choice and the session counter. The flash FAT (0xC40000) and the NAND are not written, and the next session number continues after the highest one found on the storage, so old drives are not overwritten. Import your drives first anyway. A flash that stops halfway is not covered by that.

1. Plug the board into the computer. It shows up as a USB serial port (`/dev/cu.usbmodem...` on macOS, `/dev/ttyACM...` on Linux, `COMx` on Windows).
2. Put it into download mode without pressing a button: open that port at 1200 baud and close it again. The board waits until its storage has started, flushes the logs, holds the file systems and restarts into the chip's ROM download mode.

   ```sh
   python -c "import serial; serial.Serial('/dev/cu.usbmodemXXXX', 1200).close()"
   ```

3. A new port appears, the ROM's. Write the image to it:

   ```sh
   esptool --chip esp32s31 --port <ROM port> --before no-reset --after hard-reset \
       write-flash --flash-mode dio --flash-freq 80m --flash-size 16MB 0x0 OpenCarMind-EdgeOS-2.1.0-ESP-Mosaico-ESP32-S31-merged.bin
   ```

4. The board restarts into OpenCarMind EdgeOS. The console (115200 baud on the same port) prints `OpenCarMind EdgeOS 2.1.0 running`. Pair it again from the desktop app.

Measured on the board, OpenCarMind EdgeOS 2.0.0 4aeff43: the image `EdgeOS-2.0.0-esp32s31-merged.bin` (SHA-256 `a225125d27f3906c...`) printed `OpenCarMind EdgeOS 2.0.0 running` at 4.3 s and `boot health good` at 68.0 s. That 2.0.0 image was never published. The released 2.1.0 image is built from `main` at 1053f9d. Its board checks are in the release notes and the README.

To go back to mossREV 1.2.0, flash `mossREV-1.2.0-esp32s31-merged.bin` with the same steps. It erases the NVS again, so pair again after it. Going back is not yet verified on the board.

To build it yourself, use ESP-IDF 6.1. The S31 is a preview target there, so setting the target needs `--preview`:

```sh
. $IDF_PATH/export.sh
idf.py --preview set-target esp32s31
idf.py build
```

The board's settings are in `sdkconfig.defaults.esp32s31` and its partition table in `partitions_mosaico.csv`.

## Using the desktop app with the Mosaico

The desktop app talks to the Mosaico over the same USB protocol as the S3: pairing, the drive list and import, the model switch and adding Wi-Fi networks all work the same way. Two things in the app are written for the S3. Its **Flash firmware** button is for the ESP32-S3 only (it runs esptool with `--chip esp32s3`), so do not use it for the Mosaico and follow [Flashing](#flashing) instead. And where the app says "SD card", on the Mosaico it means the board's own storage: the drive logs are on the NAND and the learned model state is in the flash. Nothing has to come out of the board.

## The apps

The launcher has a Home page and 17 apps on five more pages (2.1.0 added Health after Board, so Settings sits alone on the last page). Swipe left and right between pages, tap an app to open it, and tap Back (the round arrow at the top left) or swipe down to come home. Back is a 44 px circle with a touch area 104 px wide that reaches from the screen corner down to the first card, so a thumb from the corner always hits it.

- **Drive.** The live drive view (speed, rpm and more) and the End drive control (hold it for 1 second).
- **AI.** What the model in use sees: the manoeuvre class and the three estimates (brake pressure, flywheel torque, fuel rate).
- **Learning.** The model in use, its self-test, and what R.E.V has learned so far.
- **R.E.V and E.V.** One app per model, side by side on the launcher: its self-test, its own figures (R.E.V's fuel learning, what E.V answers) and a 64 px "Use R.E.V" or "Use E.V" button that reads "In use" for the model running. The button takes the Settings > MODEL path and is refused during a drive. While E.V runs, the Learning app dims its cards and says learning is off, and R.E.V keeps what it learned.
- **Summary.** The last drive: distance, time, economy, hard brakes, a speed and fuel chart, what the AI saw every 10 seconds, the history of the last drives, and the recent events (see below).
- **Live, Fuel, Brakes, Trip, Engine.** The live OBD values grouped by topic.
- **Faults.** Stored, pending and permanent trouble codes, ranked by severity and grouped by shared cause.
- **Board.** Firmware version, chip, memory, storage, the scheduler's job table.
- **Health** (2.1.0). Three read-only pages. Battery: charge, mode, current and power, temperature, SoH with its source (full-cycle count, partial-cycle model or "learning, n of 10 charges"), the resistance trend, the anomaly detector's state and the last battery event. Guard: the network guard's state (learning, shadow h of 2, watching, blocking with reason and minutes left), a score bar per head against its threshold, the guard counts and the last 3 guard events, with Clear block while it blocks. AI: each AI service's runs, misses, worst response and budget, and the ladder state. User manual: [docs/manual/edgeos-2.1.0.md](manual/edgeos-2.1.0.md).
- **Files.** The drive logs on the board: size, rows and date of each, its files, and delete (always behind a confirm sheet). The drive being written cannot be deleted.
- **Wi-Fi.** Search for networks and join one from the screen (see below), the saved networks with Forget, and Sync clock now.
- **Settings.** Brightness, theme, the model, the clock, units, screen off, the order of the apps on Home, the OBD adapter, Format storage, and the firmware version.

**Recent events (Summary).** The board's event list, newest first, in the same colours as the S3's events page: errors red, warnings amber. A tap opens the full list with filters (All, Warnings, Errors, Wi-Fi, Drive). A tap on a row opens its detail. Each drive also keeps its own events: the recorder copies them while the drive runs (the newest 24) and saves them with the drive's summary file, so the Drive filter shows them even after a long drive or a restart. After a restart the Summary shows the last drive again, read back from its files (the charts are not kept).

**Wi-Fi search and join.** Search for networks runs one active scan and lists up to 20 networks, strongest first, with the signal bars and a padlock for secured ones. Tap a secured network to type its password on the on-screen keyboard (letter keys 44 x 59 px, every printable character on four layouts), or tap an open one to join it with no password. The board saves the network the same way the desktop app's Wi-Fi add does (up to 8), connects once, and says what happened: connected, wrong password, or can't reach it. A wrong password for a new network is not kept. The network names show on the screen only. The serial log writes `<network>` in their place.

Wi-Fi still does one thing: it sets the board's clock from an HTTPS time server while the car is parked. It never runs while a drive is being logged. The Wi-Fi radio is on only while it is used (a clock sync, a search or a join) and is switched off after. At boot the board starts no Wi-Fi at all until its boot health check (about a minute after boot, see [Boot health](#boot-health)) is good or degraded. When the clock is not set yet, the first clock sync follows about 20 s after that. Sync clock now, Search for networks and joining a network in the Wi-Fi app start it at any time.

**Settings.** Every control is at least 64 x 64 px. A tap shows the new choice in the same frame. Saving waits until you stop tapping (500 ms after the last change, at most 3 seconds after the first), and a theme or Home-order change rebuilds the launcher once, after the taps. Before this redesign, a tap showed nothing new for 725 to 1,648 ms (measured on the board). App hiding is gone: every app is always on the launcher, and only the order can change. A board that had hidden apps shows them again after the update.

## The two models

OpenCarMind EdgeOS carries both on-board models, each re-quantized by ESP-PPQ for the esp32s31 from the same trained weights and calibration windows as the S3 files (8-bit weights, 16-bit activations):

| | CarMind R.E.V | CarMind E.V |
|---|---|---|
| File | `ml/onboard_s31/rev/onboard.espdl`, version `bdcf1bb83f01` | `ml/onboard_s31/ev/onboard.espdl`, version `621f1ce3196e` |
| Self-test on the board | exact: 0 of 64 z values, 0 of 3 estimates, 0 of 4 class scores off | exact: 0 of 3 estimates, 0 of 4 class scores off |
| Same class as the float model | 255 of 255 calibration windows, 16 of 16 test windows | 255 of 255 calibration windows, 16 of 16 test windows |
| One inference on the board | 1,960 us on mossREV 1.2.0, 2,236 us on a 2.0.0 build (09ec8f5), the timed run at boot | 4,172 us on mossREV 1.2.0 rc3 (`MODEL SET ev`) |

On the screen, the model's file shows by name: "active-estimator" for R.E.V and "ev-frozen" for E.V. The version hash above stays in the logs, the session files and the USB door. (The names were merged after the board check and are not yet seen on the board.)

Both files are exported without ESP-PPQ's int16 lookup table (`int16_lut_step=-1`). ESP-DL reads a stepped int16 table by nearest neighbour, while ESP-PPQ's simulator computes the exact ReLU. That difference was the whole gap between the chip and the PC.

A new board starts on R.E.V. To switch, tap Use in the R.E.V or E.V app, open Settings > MODEL and tap R.E.V or E.V, or use the desktop app's model switch. A switch needs the car to be parked: during a drive the board says "A drive is active. End the drive first, then switch models." When the car's computer answers but no drive is recorded yet, it says "Not now: the car link is up. Try again later." The board keeps the choice after a restart. Every model mark and name on the screen follows the model in use, and what R.E.V learned stays on the board while E.V runs. One model is loaded at a time.

## Smart swipe and Smart UI

**Smart swipe** is a small learner on the board (`main/swipe_intent.c`, 904 bytes of RAM since 2.0.0, 1,680 before). 40 ms after your finger lands on the launcher it predicts whether the swipe goes to the next page, the previous page or stays. It never moves a page itself. It learns from every launcher swipe. Once it has learned 30 swipes, and while Settings > Smart swipe is on (the default), it keeps the Home picture fresh while you rest on a page you usually leave for Home, and starts the snap at the lift when its page agrees with LVGL's. Switched off, it keeps learning and does nothing else. The AI page's ELM card shows LEARNING, ON or OFF, the swipes learned and how often it was right since the board started. Since 2.6.0 Smart swipe is not judged by the A/B test below: the board still measures every swipe with and without it, and Settings shows both 95th percentiles.

**Smart UI** measures every touch interaction the same way, by class: app opens, Back, in-app controls and list scrolls. Its first helper is a press-time prefetch: it starts building the app you are opening, or the launcher you are going back to, when your finger goes down instead of when it lifts.

The Smart UI prefetch follows the owner's rule (Smart swipe did until 2.6.0), and the rule is decided by your real use, not by a bench script (a learner trained on a script only learns the script). Per class, the board measures the time from the finger lifting to the page settling. A helper stays on only if the 95th-percentile time drops and the predicted page was ready more than 80 % of the time. The check uses at least 50 interactions on each side of a random A/B split, a one-sided Mann-Whitney test with z above 1.645, and a Holm correction across the classes. Otherwise it switches itself off. The verdicts are kept in NVS and tested again after a firmware update. Until there is a verdict, a helper does not act.

Measured in the owner's real use before any helper acted (95th percentile, lift to settled): app opens 973 ms, Back 561 ms, launcher swipes 1,055 ms. A scripted bench gave the app prefetch no gain (828 ms with and without it), and that bench result was reset on purpose, because real use decides. Smart swipe now measures from 0 to 3 seconds. Its first version stopped at 475 ms, below the owner's real 95th percentile, so it could never have passed.

## Clock, brightness and theme

The board has no battery-backed clock chip. The clock comes from Wi-Fi (an HTTPS time server), or you set it by hand in Settings > Set clock, and the chip's RTC keeps it through a soft reset. In Settings, the clock line says where the time came from: "Not set", "Estimated, not synced", "Set by hand" or "From Wi-Fi". The board saves the last known time to a file at most once a minute (on the NAND when it is mounted), so after a power cut it starts from that time and Wi-Fi corrects it later.

Brightness is a slider in Settings. The panel's brightness is a command to the AMOLED, not a backlight.

The theme is Auto (light by day, dark at night once the clock is known), Light or Dark, and it covers every app. On an AMOLED every lit pixel draws current and black pixels almost none, so Light costs more battery than Dark at the same brightness. How much has not been measured yet. Every text and ground pair in both palettes is checked by a host test for at least 4.5:1 contrast (graphics 3:1). The worst text pair is 4.58:1.

Screen off after a set time turns the panel's display off without its sleep mode. With the sleep mode, every one of 4 wakes stopped the touch controller from answering about 5 seconds later. Without it, 20 of 20 wakes were clean. If the touch controller ever stops answering anyway, the board opens it again after 30 bad reads, which took about 1 second each time it happened on the bench.

## Storage that survives resets

ESP-IDF writes each 4 KB flash sector as an erase followed by a write, so a reset between the two leaves an erased sector, and FatFs then copied a torn first FAT over the good second one. That lost the whole volume twice on the bench. Now:

- Before every software reset the logger flushes and holds the file system's lock.
- The two FAT copies are compared before mounting, and a torn copy is rewritten from the good one.
- Lost clusters are freed and torn directory entries are marked deleted.
- A volume that holds data but does not mount is never formatted on its own. Settings has Format storage for that, and it works right after boot too.
- Entering download mode through the USB port waits until the storage has finished starting.

| Bench test | Before the fix | After |
|---|---|---|
| Random software resets (restart, abort, ROM reset), volume lost | 8 of 90 | 0 of 200 |
| Screen frozen until the stall guard resets the board, volume lost | 2 of 40 | 0 of 60 |
| Entering download mode during storage start-up, sectors torn | 3 of 12 | 0 of 24 |

The reset test (`CONFIG_OCM_STORAGE_RESET_TEST`) is off in the release and never in a car build.

## The 128 MB NAND

The drive logs (`sNNNNNN.csv`, `.json`, `.ml.csv`, `.sum.json` and `drives.csv`) are written to the board's 128 MB SPI NAND, mounted at `/nand`. The flash FAT keeps the state files. NAND writes go over their own SPI bus and never turn the flash cache off, so a log write no longer stalls the screen or the other tasks the way a NOR flash write does.

- The NAND runs on SPI3 at 20 MHz with the Dhara flash translation layer (`espressif/spi_nand_flash` 1.4.4) and a FAT16 volume with two FAT copies.
- A blank NAND is formatted at the first boot. A NAND that holds data but will not mount is never formatted on its own.
- Drives logged before the update are moved from the flash to the NAND once: each file is copied, synced, read back and compared (size and CRC) before the flash copy is removed. A reset in the middle of the move leaves either the old copy or two identical copies, never none.
- The desktop app lists and imports drives from both stores while the move runs. A drive on both is shown once.
- Format storage formats the NAND (about 15 seconds) and removes the drive logs still on the flash. The state files are not touched.
- Without a working NAND the board logs to the flash FAT as before.

The NAND's speed, its power draw and a reset-injection run on it are part of the board check for this release and are not in this guide yet. The store rules, the move and the volume repair are covered by host tests (652 checks, the repair at 19 reset points).

## Swiping between pages

Pages slide as cached pictures sent straight to the panel while your finger moves.

| | Frames per second | Median frame while sliding |
|---|---|---|
| Before (plain LVGL redraw) | 4.4 | not logged (mean 210 to 270 ms) |
| mossREV | 17.9 over a whole run | 29 ms (compose 8 ms, send 5 ms) |

A full 480 x 480 frame takes 23.6 ms on the panel link (measured), so a full-screen redraw cannot get faster than that.

## The OS layer

OpenCarMind EdgeOS treats the firmware as a small operating system. The parts that already existed (the scheduler checks, the reset-safe storage, the self-tested models, the self-checking Smart features) now sit under one OS layer with fixed rules. The layer adds no task. It runs inside the board task, the screen task and the jobs that already exist. Its parts take 84 bytes of static internal RAM, and moving Smart swipe's own gate into it gave back 776 bytes.

```
+----------------------------------------------------------------------+
| APPS        Drive, AI, R.E.V, E.V, Summary, Fuel, Faults, Board, ... |
+----------------------------------------------------------------------+
| SHELL       launcher, slide, status bar, sheets, theme, settings     |
+-----------------------+----------------------+-----------------------+
| AI SERVICES           | ADAPTIVE UI          | CAR SERVICES          |
| E.V and R.E.V models  | Smart swipe          | OBD over Bluetooth    |
| R.E.V learner         | Smart UI prefetch    | drive recorder        |
+-----------------------+----------------------+-----------------------+
| OS LAYER    runlevels, one reset path, boot health, model admission,  |
|             service contracts, degradation ladder, feature gate,      |
|             UPS power state, battery safety, A/B rollback (prepared)  |
+----------------------------------------------------------------------+
| KERNEL      scheduler monitor (deadlines, response times, stalls,     |
|             CPU reservations), safe mode, event ring, clock, storage  |
|             (flash FAT, NAND, quiesce), USB door, Wi-Fi clock         |
+----------------------------------------------------------------------+
| BOARD       pins, safe pin state, I2C, gauge, display, touch, USB     |
+----------------------------------------------------------------------+
| ESP-IDF 6.1, FreeRTOS on 2 cores, ESP32-S31, 32 MB PSRAM             |
+----------------------------------------------------------------------+
```

The rules live in one plain C file (`main/os_core.c`) that the host tests check. The firmware side is `main/os.c`. Files that the S3 build also uses call the OS through two macros in `main/os_hooks.h`, which turn back into the old S3 code on the S3, so the OS layer leaves the S3 firmware byte for byte the same.

### One reset path

Every reset the firmware asks for goes through `sys_reset(reason)`: the REBOOT command, the USB download door, the restart after a format, the screen stall guard, the scheduler's restart of a hung job and, when enabled, the battery power-off and the rollback. Each one runs the same steps in the same order. First it sets the "asked for" mark, so the next boot does not count it as a crash. Then it flushes and locks the flash FAT and the NAND, and only then does it reset. The stall guard and the hung-job restart leave the mark out on purpose, because three of those in a row should still put the board into safe mode. The next boot says in the log which reset ended the last run.

### Runlevels

The board is always in one or more of six states, called runlevels:

- **Boot**: start-up has not finished.
- **Safe**: three crashes in a row. The model and the learner stay off.
- **Parked**: nothing else holds.
- **Driving**: a drive is recorded, or the car's computer answers and rows are logged. Searching for the adapter, connecting to it, and an adapter in a parked car with the engine off keep the board Parked. (This rule was merged after the board check and is not yet seen on the board.)
- **Saving**: the battery is too warm and the board sheds load, or, with the UPS option only, USB power is gone and the board runs on its battery.
- **Update**: a reset, a door entry or a format is running.

Each service has a list of runlevels it may run in. A service runs only if every runlevel that holds allows it. So in safe mode while driving, both sets of limits apply. The services never ask which runlevel holds. They only ask "may I run now". This is how PebbleOS does it. Switching models, setting the clock, formatting, editing Wi-Fi networks, using the Wi-Fi radio and the USB door's commands all go through this one check. Safe mode still allows a format, the clock, the door and Wi-Fi, so the board can always be repaired. The Board page shows the runlevel.

### Boot health

About a minute after boot the board gives itself one verdict: good, degraded or bad. It looks at the model's self-test, the flash FAT check, the NAND, the first screen update, the touch controller and the scheduler's deadline record.

- **Bad** means this firmware should not be kept: the screen never updated, or the board is in safe mode.
- **Degraded** means it runs but something is off, for example a model self-test that does not match, a repaired store, no NAND, missed deadlines or a slow start.
- **Good** is everything else.

The verdict also lets Wi-Fi start. The boot is when the board has the least internal RAM free, so it starts no Wi-Fi before the verdict. On good or degraded the Wi-Fi task starts and syncs the clock. On bad, Wi-Fi stays off for this boot (the event list says "Wi-Fi held") until you start it in the Wi-Fi app.

A damaged store counts as degraded, not bad, because older firmware would not fix the data. The verdict goes into the boot log, the events list and the Board page.

### Model admission

A model is a real-time job, not a plain function call. When a model loads at boot or on a switch, its measured run time from the self-test, doubled for safety, is checked with response-time analysis. The analysis asks: if every job on that core starts at the same moment, does each job still finish before its deadline? For a job i with run time C, period T and deadline D, its worst-case response time R solves

R = C_i + sum of ceil(R / T_j) x C_j over the higher-priority jobs j on the same core,

and every job needs R ≤ D. If any job would miss, the model is refused and the old one stays. The log shows each job's R and the margin. The doubling is there because one measured run is not a worst case.

### Service contracts

Each model and learner declares in one table: how often it runs, its deadline, how long it may be silent before it counts as stalled, how much CPU it may use (the R.E.V learner gets 2 % of a core in 30 ms bursts), how it tests itself, which model replaces it when it does not load (R.E.V falls back to E.V), and which runlevels it may run in. The board registers the jobs from this table, so the numbers exist in one place.

### Degradation ladder

If the model starts missing its deadlines, the board gives up comfort before function, one step every 10 s while misses continue:

1. The AI services run at a tenth of their rate with their learned heads off, and the network guard evaluates every 4th 5 s window. Checked on the board for the estimator (13757fd). The guard's rate is built and is being checked on the board.
2. The screen draws half as many frames, and the AI services pause.
3. The R.E.V learner pauses. What it learned is kept.
4. The model's inference pauses. The same model stays loaded.

Misses of the screen or of the AI services alone reach step 1 only. A minute without misses takes one step back, in reverse order. The ladder never switches to another model. Models change only while parked and only when the owner asks. The last step is undone only when parked, so the model does not go on and off during one drive.

### Feature gate

The Smart UI prefetch is a feature that must prove itself on the board (Smart swipe was too, until 2.6.0 made it the user's switch). Such features are run by one OS service. A feature tells the OS its class (which kind of touch it helps), its action, and which measurement judges it. The OS splits the touches 50/50 between "feature on" and "feature off", compares the finger-lift-to-settled times with a Mann-Whitney test, corrects for testing several features at once (Holm), saves the verdict for each firmware version, and switches the feature on or off. A feature cannot see or change the thresholds. The rule is still the owner's: keep a feature only if its slow cases (the 95th percentile) get faster and it was ready more than 80 % of the time.

### Battery as a UPS (off by default)

The board can run on its small battery when the car's USB goes away. With the UPS option on, two gauge readings in a row that show the battery discharging start a grace period: the logs are flushed, the screen dims and the board refuses changes. Cranking the engine drops USB for a few seconds, so if USB comes back within 15 s everything returns to normal. If not, storage is closed and the board turns itself off through the power switch line (GPIO57). At 3.4 V on battery it turns off at once, before a brown-out can hurt a write. This stays off until the board's real draw and the gauge's current sign are measured.

### Battery safety

The Mosaico has a small 3.7 V, 65 mAh cell. It is charged by a TP4057 at about 65 mA (set by a 15 kOhm resistor) and watched by a BQ27220 fuel gauge.

The firmware cannot stop or limit charging. The TP4057 has no enable pin and no temperature input, its two status pins only drive the charge LED, and its supply comes straight from USB through diodes, with no switch the firmware could open. So whenever USB is plugged in, the cell is charged to full and held there.

What the firmware does, every 2 seconds:

- **It reads the gauge**: voltage, current, temperature, state of health, cycle count and the gauge's status flags. The Board page shows the current, whether the board runs on USB or battery, and the temperature. The temperature comes from the gauge's own sensor, because the board has no sensor on the cell itself. It is close to the cell, but it is not the cell.
- **Hot on USB (45 C)**: the board lowers its own heat. Wi-Fi and the R.E.V learner stop, the screen dims and a warning appears. It goes back to normal at 42 C.
- **Too hot (60 C)**: the board stops safely. The logs are flushed, storage is closed so no write can be torn, and the screen stays dimmed. Once it has been at or below 57 C for 30 seconds it restarts by itself.
- **Over-voltage (4.25 V)**: the cell should never go above the charger's 4.2 V plus its tolerance. If it does, the charger is faulty. The board stops safely the same way, logs a charger fault and stays stopped until it is restarted.
- Each step needs two readings in a row, and a reading that makes no sense (for example 300 C) is ignored, so one bad reading never stops the board.

These thresholds are placeholders until the cell's own datasheet is known. They can be changed in the build settings. Turning the board off through its power switch line (GPIO57) is prepared, but stays off until it is tested on the board.

**The gauge is not set up for this cell yet.** It still assumes TI's default 3000 mAh, so its charge percentage and health figures mean little. A debug build has a command that sets the gauge to 65 mAh. It is never run by itself, and it writes nothing unless the gauge's stored values match what the code expects.

**Real charge limiting needs a hardware change**, for example a switch on the charger's supply that a GPIO controls, or a charger with an enable pin or I2C. With that, the firmware could hold the cell at about 80 % like a phone's optimised charging.

**Aging.** A lithium cell kept at 100 % all the time ages faster, and heat makes it much worse. A board that stays on car USB and sits in a hot car in summer will lose battery capacity over months. If the board lives in the car, keep it out of direct sun.

### A/B slots and rollback (prepared, not in use)

The flash has two 6 MB app slots, and today only the first one is used. The rollback option is prepared but off, because it needs a change to how the board is flashed, and that is the owner's call.

How it would work: the bootloader's rollback setting gives a new image exactly one boot to prove itself. The boot health verdict confirms the image when it is good or degraded. When it is bad, the board goes back to the other slot. The rollback counts as asked for, so the old image does not start in safe mode.

What the flashing would need:

- **flash.sh**: write the new app to the slot that is not running (0x620000 when the board runs 0x20000), then write an otadata entry for that slot in the NEW state (sequence number, its CRC32, state 0). esptool and IDF's otatool can write the slot, but otatool leaves the state at "undefined", which turns rollback off, so flash.sh needs a small otadata writer of its own.
- **Merged images**: they erase otadata and NVS. They stay the recovery path, not the update path.
- **The USB door**: it would stay as it is. The ROM download mode it enters can write the inactive slot like any other address. No new desktop-app command is needed.
- **Timing**: the verdict comes at 65 s. A power cut in the first minute after an update would also roll back. Confirming earlier, after the first screen update and the storage mount, is an option.

## AI services in 2.1.0

Three services share the AI worker (priority 1, admitted by response-time analysis, see the README section "AI services in OpenCarMind EdgeOS"):

- **bat**: the battery SoC estimator and, new, the SoH ridge regressor (`main/bat_soh.c`, `main/bat_soh_model.h`). It computes the regressor's charge features on the samples the estimator already gets and learns the cell's reference from its first 10 usable cycles (NVS "ocm_bat"/"soh"). A usable cycle needs a charge from 3.60 V or lower into the CV part and a discharge from full to 30 %, so a top-up gives no sample. A count from nearly empty to full wins over the model.
- **banom**: the battery anomaly detector (`main/bat_anom.c`, `main/bat_anom_core.c`): 60 s windows of the 2 s gauge samples, 9 features, the autoencoder alarm only, a 24 h warm-up kept in NVS, statistics updated only on clean windows. An alarm writes an event and shows the banner. It never acts on power.
- **ids**: the network guard (`main/ids_svc.c`, `main/ids_core.c`, `main/ids_model.h`). The radio callbacks only count and set bitmap bits (`main/ids_hooks.h`, audited by `tests/host/ids_audit.sh`). Every 5 s the step runs the BLE scan's rotation detector, the car link's timing head (advisory) and the Wi-Fi round's scan and deauth rules. After two hours of shadow, a block stops pairing offers and re-pair requests, narrows the scan to the paired adapter through the controller's accept list, stops the Wi-Fi round with the clock kept, and keeps rows out of the learners. The guard never cuts the paired link, transmits, pairs or sets the clock. A block lifts 10 min after the last anomalous window. Settings > Network guard: blocking on or off.

The admission self-test of every service runs 5 times and the fastest run decides, with one retry 30 s later, because one wall-clock run can be preempted (one boot of 7 on 13757fd measured 26,089 us).

## Pairing safety

Built, not yet checked on the board. Three rules keep the saved OBD adapter honest. They are compiled for the Mosaico only (`CONFIG_OBD_BLE_PAIR_CONFIRM` on and `BOARD_MOSAICO`), and the S3 image does not change. The rules are pure C in `main/adapter_guard.c` and `main/clock_set.c`, host-tested by `make -C tests/host guard` and `make -C tests/host clock`.

- **Fingerprint (R1).** The saved adapter is no longer known by its address alone. On the first link after the pairing yes, the board stores one 32-bit FNV-1a hash per field in NVS (`obdble/fp`, 48 bytes): address type, advertised name, service UUIDs and maker id (per packet kind), the serial line `adapter_choose()` picked, and the ATI and AT@1 replies. The protocol is a soft field. The VIN is never a field. On a mismatch the link stays up, the session file gets `"adapter_check": {"result": "changed"}`, the R.E.V learner and the pattern model get no rows, and when parked the screen asks "This adapter looks different. Use it?" (Use it, Not this one, 30 s). Only Use it re-learns the fingerprint. Not this one leaves the saved address alone for 10 minutes. While driving there is no question until the car is parked.
- **No silent re-pair (R2).** NimBLE in IDF 6.1 re-pairs by itself as a central when the saved key is refused, and never sends `BLE_GAP_EVENT_REPEAT_PAIRING` to a central. The board copies the bond at connect and compares it after each encryption. Parked: the link is held and the screen asks "The adapter asks to pair again. Allow?" (Allow, Don't allow, 30 s). Driving, or with another question open: the old key is put back, the link stays and is marked. The event handler uses the same table.
- **Clock jump guard (R6).** A Wi-Fi time more than 24 h ahead of a clock that came from Wi-Fi, or more than 10 min behind it, is refused and logged. Hand-set, estimated and unset clocks are not guarded. The 2026 to 2099 range comes first, as before.

The 1200-baud download door is not touched: `mosaico_console.c` and `os.c` are unchanged, and none of this code runs in the door's timer. Pairing with a real LELink has not been tried on this board.

## Known limits

- **A panic in the middle of a write can still damage a file.** The volume survives, but 21 of 200 reset-test cycles damaged a file, almost all of them after a panic, which cannot flush first. There is no journal.
- **A true power cut is not tested.** The bench covered software resets, aborts and ROM resets. A setting changed less than 500 ms before a power cut is lost.
- **Flashing the merged image erases the NVS** (see [Flashing](#flashing)). That includes the NAND's "format in progress" flag, so do not flash while a format runs.
- **The download door needs no pairing.** Anyone with the cable can open the port at 1200 baud and put the board into download mode. That is how flashing works without buttons.
- **A theme switch pauses the screen once.** It rebuilds the launcher and the open app in one go. On the bench the launcher took 267 to 542 ms and the Settings page 249 to 714 ms. The switch waits while the Wi-Fi password page or the clock picker is open.
- **Wi-Fi.** Enhanced-open (OWE) networks are shown as secured and ask for a password. WEP and WPA-TKIP-only networks end with "Can't join: the board does not support this network's security type." The Wi-Fi radio is switched off between clock syncs, searches and joins. There is no Wi-Fi upload of drives: they come over the USB cable.
- **The events list keeps the newest 10 events since boot**, in RAM. Each drive saves its own newest 24.
- **LVGL is not pinned to one version** in the build, and two screen features depend on LVGL 9.5 internals.
- **The Wi-Fi fixes of this release are for the Mosaico only for now:** the cleanup that could forget the network that just connected, the network names in the serial log, and the lock around adding and forgetting networks over USB. The S3 copies come with a later S3 release, because the S3 build stays byte-identical to the current S3 release.

## Coming next

OpenCarMind EdgeOS also uses the S31's pixel-processing accelerator and 2D-DMA for the screen (the slide and large LVGL fills and copies, with a CPU fallback). Its board numbers come from the 2.0.0 board check. After 2.0.0: the battery as a UPS once its draw is measured, the A/B rollback once the flashing flow is decided, and a resource manager for pins and buses.

## Licences

- OpenCarMind: MIT.
- Tabler Icons v3.51.0, 14 of the launcher's app icons (the R.E.V and E.V apps show their own marks): MIT, Copyright (c) 2020-2026 Paweł Kuna.
- Fonts on the screen: LVGL's built-in Montserrat fonts, under the SIL Open Font License 1.1, with the Font Awesome 5 symbols LVGL merges into them, under the Font Awesome Free licence.
- No Inter font ships in the firmware. The desktop app's stylesheet names Inter first but uses it only if it is installed on the computer.

The full notices are in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).
