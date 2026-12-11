# Home central firmware (prototype)

One common core (`src/`) and one folder per board (`boards/<board>/`):

| Board (PlatformIO env) | Screen | Input | Web flasher |
|---|---|---|---|
| `waveshare-c6` — Waveshare ESP32-C6-LCD-1.47 | 172×320 portrait, SPI | BOOT button | `flash/` (menu « Appareil ») |
| `lilygo-t-hmi` — LilyGo T-HMI (ESP32-S3) | 320×240 landscape, 8-bit parallel | touch + BOOT button | `flash/` (menu « Appareil ») |
| `onx3248g035` — Open Nextion ONX3248G035 (ESP32-S3) | 480×320 landscape, SPI (full-screen layout) | touch + BOOT button | `flash/` (menu « Appareil ») |
| `c3-oled` — ESP32-C3 super mini | 128×64 monochrome OLED SH1106, I2C | 4 buttons (OK, back, up, down) | `flash/` (menu « Appareil ») |

Status: the C6 and the T-HMI run; the T-HMI dashboard (0.16.0) and the ONX3248G035 (0.19.0) have only been checked with the screen tests on a PC and a build.

Build: `pio run -d platform/central -e <env>`. Screen tests on a PC: `tests/run_screen_tests.sh <ArduinoJson.h folder> [image folder]` (also runs the dashboard logic tests).

## Adding a board

1. `boards/<name>/board_config.h`: `HP_BOARD_ID`, `HP_BOARD_NAME`, `LCD_W`, `LCD_H`, `HP_HAS_TOUCH`, `HP_PIN_BUTTON`, `SD_MOUNT` and the pins.
2. `boards/<name>/board.cpp`: the functions of `src/board.h` plus `lcdBlit` (`src/draw.h`).
3. `boards/<name>/partitions.csv` and an `[env:…]` in `platformio.ini`; add it to `.github/workflows/central.yml` and `tools/build_site.sh`.

The core picks the layout from the screen shape (`screen.cpp` portrait; `screen_wide.cpp` landscape information and pairing screens, `screen_dash.cpp` landscape touch dashboard). Both assume at least 172×320 or 320×240; another size needs a layout check with the screen tests.

## ESP32-C3 super mini + OLED

A small central: ESP32-C3 super mini (4 MB flash, no PSRAM), SH1106 128×64 OLED on I2C (0x3C), four buttons to ground (internal pull-ups), a microSD module on SPI and, optionally, a Bosch BMP180, BMP280, BME280 or BME680 on the same I2C bus (0x76 or 0x77). Status: never tried on the hardware, built by CI only.

Pins (Arduino C3 defaults, in `boards/c3_oled/board_config.h`): I2C SDA 8, SCL 9 (the on-board LED shares GPIO 8 and may flicker); SD SCK 4, MISO 5, MOSI 6, CS 7; buttons OK 10, back 3, up 0, down 1. GPIO 2, 8 and 9 are strapping pins and are not used for buttons.

There is no colour screen, so the build leaves out `screen.cpp`, `screen_wide.cpp`, `screen_dash.cpp`, `dash.cpp`, `draw.cpp` and `fonts.cpp` (`build_src_filter`); `src/screen_oled.cpp` draws the same screens with U8g2: the mascot (64×64, 1 bit, `images_oled.h` from `python3 tools/gen_oled.py`, Kids theme) on the left, text on the right. Resting: clock and date, the fox and the rabbit taking turns each minute and asleep at night; then today's weather and the sensor readings for 5 s each. Routines: the step's pose (or the mood), the child's name, the schedule gauge, the final step and its time. Brightness is the contrast (dimmer at night).

Buttons: **OK** does what BOOT does on the other centrals (short press: information page or pairing approval; 2 s: screen off or on; 5 s: clear Wi-Fi; on a satellite 10 s: promote). **Up/down** step through the pages (clock, weather, sensor, each running routine); **back** closes the information or code page and returns to the automatic rotation, which also comes back after 30 s without a press. Any button wakes a sleeping screen.

The sensor uses the common driver (`src/env.h`, `HP_HAS_ENV 1`, the board's `env_bus.cpp` on the screen's I2C bus): searched at boot and while missing, read once a minute, shown as a page on the screen (temperature, humidity on BME chips, pressure) and its chip on the information page.

## Open Nextion ONX3248G035

3.5″ 320×480 ST7796 on SPI, CST826 capacitive touch and PCF8574 expander on I2C (the expander drives the screen reset), microSD in SD/MMC 1-bit, 16 MB flash and 8 MB PSRAM (same partitions as the T-HMI). Pins come from the [vendor repository](https://github.com/OpenNextion/OpenNextion-SKU-ONX3248G035) (`Example Programs`).

The screen is used in landscape (480×320), but the layouts are drawn for 320×240: the existing dashboard is shown in the middle, with a black border (`VIEW_X`, `VIEW_Y` in `board_config.h`; a touch on the border is ignored). A native 480×320 layout comes later. `LCD_MADCTL` sets the orientation (`0xE8` to turn it 180°); the touch coordinates follow it. Any board can be the primary or a satellite: the role is chosen at run time (pairing, `promote`).

## LilyGo T-HMI

![Simulated screens](boards/lilygo_thmi/apercu.png)

Pins and display settings come from the [vendor repository](https://github.com/Xinyuan-LilyGO/T-HMI). If the picture is upside down, set `LCD_MADCTL` to `0x60` (and swap the touch bounds).

The T-HMI is the household dashboard, with five tabs at the bottom (logic in `dash.cpp`, drawing in `screen_dash.cpp`):

- **Accueil**: clock, date and mascot; today's and tomorrow's weather; the next events; the bins reminder (tap when they are out, tap again within one minute to undo) or else the shopping count.
- **Agenda**: events and birthdays of the next 14 days, a colour per person, paged. A timed event of today disappears one hour after its start.
- **Routine**: two children per page, three steps each; tap a step to tick or untick it. Gauges are shown while a routine is running.
- **Courses**: tap an item to tick or untick it; the order stays put while the tab is open. Items are added from the app.
- **Plus**: weather, network information (« Code », « Éteindre », « Retour »), pairing code (primary only), screen off.

A starting routine wakes the screen and shows its tab; after the delay without touch (30 s by default) the screen goes back to the routine, or to Accueil when there is none. **Off windows** (21:00–06:30 by default) and the delay are set per central in the app (⚙️ → Appareils), stored in the household config as `screens[<"primary" or satellite name>] = {"delay": seconds, "off": [{"from":"HH:MM","to":"HH:MM"}]}`; an empty list means never off. Outside the windows the screen stays on. Inside one, a touch wakes it without activating anything and it goes off again after the delay; a routine, a pairing request or a fault keep it on. Data received does not wake it. A blue dot marks where a touch was read on the information and pairing screens, and the serial console prints raw values for every touch; if the dot is far from the finger, adjust `TOUCH_RAW*` in `board_config.h`.

## Several centrals in one home

The first central is the **primary**: it keeps the SD journal, the paired devices and the name `homeplanner.local`. A new central (nothing paired, journal empty) looks for a primary on the network before announcing itself. If it finds one it asks to join (`POST /pairing/request` with `{"peer":true,"name":…}`, a 5 min window) and waits: a short press on the primary's BOOT button, or an adult/admin phone (`POST /devices/join {"approve":true}`, shown in the app under Devices), accepts it. It then restarts as a **satellite**: no SD card needed, network name `home-xxxx.local`, it reads the primary's `config` and `progress` entities and the `bins` and `shopping` lists (touchscreens also read the agenda lists `events0`–`events7`) every 15 s (`GET /sync/snapshot?types=…`, with its own token, a « peer » device) and shows the same data. Phones and the watch stay paired with the primary; a satellite does not serve the sync API. A peer may write only routine steps (`progress`) and the `bins` and `shopping` lists (ticked on its touchscreen; update the primary to 0.16.0 for `shopping`); anything else gets `forbidden`. The snapshot `types` filter also takes `type:id` (e.g. `list:bins`). Bins are due from 18:00 the evening before until 16:00 the day. Removing the peer in the app's device list makes the satellite ask again; after 10 min without an answer it stays standalone. `peer-forget` on the serial console forgets the primary. **Replacing the primary:** the primary keeps a copy of the pairing key and of the paired devices (phones, watch, satellites) in `/sd/home/devices.tsv` next to the journal. Move its SD card into another central: if that central has no paired device, it takes the key and devices from the card at boot, so nothing has to be paired again (the card holds the tokens in clear text, like the central's flash). **Satellite with its own SD card:** it copies the primary's journal (`GET /replica`, peers and admins only, streamed checkpoint, verified before commit; at most once a minute and only when something changed) and `devices.tsv` (every 5 min), so it can be promoted without moving the card. A satellite becomes the primary with `promote` on the serial console, or by holding BOOT 10 s then releasing (5 s releases still clear Wi-Fi): it forgets the old primary, skips the search for one at the next boot, and mounts its SD card (insert the old primary's card first). Each read carries `X-HP-Firmware` and `X-HP-Board` headers; `GET /devices` lists them with the satellite's address and the primary's own `central` info. A satellite not read for 14 days (wall-clock date, saved at most every 30 min) is removed by the primary; the app flags those unseen for more than 24 h.

## Web flasher

The Pages site serves one flash page, `flash/`, with a device menu fed by `web/flash/devices.json` (add a line there and in `tools/build_site.sh` for a new board): install or update from Chrome/Edge on a computer, no PlatformIO needed (`tools/build_site.sh`). Leave "Erase device" unchecked when updating.

## First boot / Wi-Fi setup

The firmware initializes the display first, then attempts the saved Wi-Fi networks. If none are configured or reachable, it starts a setup access point:

- SSID: `HomePlanner-XXXX` (suffix derived from the board MAC)
- Password: none (open network) while no Wi-Fi is saved; afterwards `homeplan1` by default, shown on the info screen, or the one chosen in the portal (8+ characters; hidden from the screen; BOOT 5 s clears Wi-Fi and resets it)
- Portal: `http://192.168.4.1/` (also `http://192.168.4.1/_cfg`)

Connect a phone or PC to that network, enter the home Wi-Fi SSID and password, then save. The device stores up to five networks in NVS and restarts. The setup AP password is currently a shared prototype default; this must be made configurable before wider deployment.

On the C6 the screen goes to sleep after 15 minutes without activity (button, touch, data received from a phone or the watch, pairing); a sync that changes nothing does not count. It stays on during routines (as defined above) and while Wi-Fi setup or storage needs attention. Any activity wakes it; a screen switched off by hand stays off until pressed. The T-HMI follows its off windows instead (see above).

BOOT button: short press shows the information page for 30 s; hold 2 s to switch the screen off or on; hold 5 s to clear saved Wi-Fi settings and restart into setup mode. Serial monitor is 115200 baud; `s` prints status, `compact` compacts the journal now, `x` clears Wi-Fi settings, and `ota-token <secret>` stores the OTA token in NVS.

If the Wi-Fi link drops, the device waits 30 seconds before opening the setup access point. While nobody is connected to that access point, saved networks are retried every 2 minutes.

## Display and recovery behavior

On the C6 routine screen the mascot follows the current step (`POSE_*` in `life.h`, images in `images_poses.h` generated by `python3 tools/gen_images.py poses`, default theme only, 32 colours) while things go well, then the mood takes over; under the clock come the routine's final step and its time ("à 08h22"). The ONX3248G035 can flip its screen by 180° at run time (« Écran retourné » in the app, `screens.<key>.flip`; `boardFlip()` sets MX/MY and the touch mapping follows) and reads a BMP180/BMP280/BME280/BME680 on its I2C bus (`env.cpp`, tested on the datasheet examples; temperature, pressure and humidity, no gas; shown as « Maison » on the home screen and weather tab). On the touch boards the home screen does the same: while a routine runs, the left-hand mascot (fox or rabbit by time of day) takes the pose of the first child's next step unless they are late, and sleeps at night outside a routine (`homePose` in `screen_dash.cpp`; the 96 px and sleeping variants are only linked into touch boards). The firmware.bin is at 98.6 % of the 1.875 MB slot: the `Flash:` percentage printed by PlatformIO undercounts by tens of KB, so CI runs `tools/check_firmware_size.py`.

The display is initialized before SD mounting. It shows boot progress, then (on the C6) a resting screen with the mascots and the time (NTP). The information page (Wi-Fi/IP, SD, journal, pairing key) appears on BOOT, and stays on screen while Wi-Fi setup is needed or storage fails. While resting, the clock alternates with today's weather icon (20 s / 5 s) once the app has chosen a town: the central asks Open-Meteo hourly with the rounded position (HTTPS, certificate not verified). From one hour before a routine deadline, or from the first checked step, until 15 minutes after it, each child's routine is shown in turn with a schedule gauge and a reacting mascot, using the same rules as the watch (`hp_core`). Colours follow the time (`gfx.h`): a light day theme, and from 20:00 to 7:00 a soft blue night theme with a dimmer backlight. Bitmaps (with transparency) are generated by `tools/gen_images.py`, the smoothed [Nunito](tools/NUNITO-LICENSE.txt) fonts by `tools/gen_fonts.py`. On the C6 the screen and SD share SPI2, matching the Waveshare sd-server board implementation; the T-HMI uses SD/MMC (1 bit).

Missing or damaged SD/journal storage no longer prevents Wi-Fi setup, HTTP diagnostics, or the status screen from starting. The firmware never formats the microSD card automatically.

## API

- `GET /api/v1/health` (public)
- `POST /api/v1/pairing/request` (no token; opens a 60 s pairing window: screens show the household code, and a short press on BOOT approves)
- `POST /api/v1/pairing/claim` (no token; `{"code","name"}` with the household code, or `{"request_id","name"}` after the button press (the request body of `/pairing/request` may carry `"admin":true`: the device paired that way becomes admin), `202` until pressed; returns the device `token`. `403` wrong code, `429` after 5 wrong codes (5 min), `410` window expired, `409` 8 devices already paired)
- `GET /api/v1/devices` (token): paired devices with `member`, `kind` (1 child, 2 adult), `validated`, `admin` and `pending` (identity requests waiting; adults and admins see every device, other devices only themselves)
- `POST /api/v1/devices/identify` `{"member","kind"}` (token): « who am I »; a non-admin device then waits for validation
- `POST /api/v1/devices/validate` `{"id","approve"}` (adult or admin): accept, or refuse (the device is removed)
- `POST /api/v1/devices/admin` `{"id","admin"}` (admin): name or remove an admin (one always remains)
- `POST /api/v1/devices/revoke` `{"id"}` (token): remove a device (yourself; an admin any device; an adult only devices without adult rights)
- `GET /api/v1/sync/snapshot` (device token; carries `me` — this device's identity and rights — and `pending`)
- `POST /api/v1/sync/push` (device token; `config` and the `contacts`, `places`, `bins` lists need adult rights, otherwise the command's result is `forbidden`; 1 to 4 commands, entity types `config`, `progress` and `list` (ids `shopping`, `contacts`, `places`), payload string up to 12 KiB)
- **Updates from the site:** each central reads `https://lstux.github.io/HomePlanner/flash/<dir>/manifest.json` (`HP_UPDATE_BASE`, `<dir>` = `c6`, `thmi` or `onx3248`; `ota.md5` and `ota.size` added by `tools/build_site.sh`) 90 s after boot then once a day. `GET /api/v1/update` returns `{current, latest, available, auto, pending, rolled_back, error}` (`?check=1` reads the site now; the same object is in `/health` as `update`). `POST /api/v1/update` (same rights as `/ota`) answers 202, then the central downloads `firmware.bin` over HTTPS into its other slot and restarts; the app uses it and falls back to `/ota` for firmware older than 0.17. With `updates.auto` in the family config (admin checkbox in the app), each central installs between 03:00 and 04:30 (minute picked from its MAC, one try per night). After any update (site or `/ota`) the new firmware must reach Wi-Fi within 3 min, otherwise (or if it crashes before) the chip goes back to the previous one; a version that went back is never installed again at night. Serial: `update-check`, `update`. The info screen shows the version and the one available.
- `POST /api/v1/ota` multipart field `firmware`, header `X-HomePlanner-OTA` (service token) or `X-HomePlanner-Key` of an admin phone. A satellite asks the primary whether the key belongs to an admin. The app (⚙️ → Appareils) offers « Mettre à jour » when the site publishes a newer `flash/<board>/firmware.bin`, uploads it to the primary or to a satellite's address, then waits for `/api/v1/health` to report the new version.
- `GET /` or `/_cfg` setup portal (setup AP only)

## Pairing

Each device (phone, watch) gets its own 16-character token, kept in NVS (up to 8 devices) and sent in `X-HomePlanner-Key`. Removing a device from the app's settings cuts only its access. Two ways to get a token:
- **Code**, on boards with a screen: an 8-character household code is generated on first boot and shown on the information page and the pairing screen; entering it in the app (or on the watch, which exchanges it for its own token on the first sync) pairs the device. Five wrong codes lock this for 5 minutes.
- **Button**, on every board, including those without a screen: the app asks for a 60 s window, and a short press on the BOOT button approves it; the app then receives its token without typing anything.

## Household roles

Every device has a role. The first device paired (or the first after `unpair-all`) is **admin**. Any other device picks « who I am » (a member of the household list, adult or child) and has no rights until an adult already validated, or an admin, accepts it. Only admins and validated adults have adult rights (household settings, contacts, places, bin rules, the device list, validation); the central enforces them. A member can have several devices. Admins can name other admins. If every admin phone is lost, pair a phone from the app with « Devenir admin » (settings → Moi): a short press on BOOT proves physical access and makes it admin. Houses paired before 0.11.0 keep their devices: the oldest becomes admin, the others choose who they are. The central screen does not show pending requests yet.

Serial commands: `key` prints the household code, `newkey` replaces it (paired devices keep working), `devices` counts paired devices, `unpair-all` removes them all (every device must pair again). Clearing Wi-Fi settings keeps the code and the devices. Upgrading from firmware before 0.10.0: every phone and the watch pair once again.

The CORS allow-list accepts `https://lstux.github.io`, `https://homeplanner.lslinux.org` and localhost development origins.

## Partitions

The T-HMI (16 MB) has two 6.25 MiB application slots. The C6 4 MB layout has two 1.875 MiB OTA application slots and a 64 KiB coredump (the unused data partition was removed in 0.9.0, when the firmware outgrew the former 1.625 MiB slots). Firmware must fit in either slot: check the CI build size when adding features. Updating from an older layout works from the flash page without « Erase device » (Wi-Fi and key live in the NVS, which has not moved).

## Security / prototype limitations

- The setup AP is open on first setup, then uses the default password `homeplan1` unless you change it in the portal; do not use this firmware on an untrusted or shared radio environment.
- Tokens travel over plain HTTP; roles are enforced by the central, but anyone with physical access to the central can become admin with the BOOT button. Keep the device on a trusted LAN; do not port-forward it.
- Contacts (names, phone numbers, places) travel over plain HTTP and are stored unencrypted on the SD card.
- The SD journal is compacted automatically (docs/persistence-journal.md); `/api/v1/health` reports `journal_bytes` and `journal_generation`. Not yet tried on the board. Do not go back to 0.4.0 once a compaction has happened.
- HTTP is unencrypted; OTA token transport is not suitable outside a trusted LAN.
- No signed firmware yet: a central trusts the project site over HTTPS (Mozilla root certificates from the framework) and checks the md5 from the manifest.
- The portal currently accepts a manually entered SSID; it does not yet scan and list nearby networks.
- Firmware build and physical validation are still required. Display offsets, colors, SD mounting, captive portal behavior, and OTA need checking on the actual board.
