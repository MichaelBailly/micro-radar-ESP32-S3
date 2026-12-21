# Vitruve

An animated Vitruvian figure for your desk, built with an ESP32-S3 round
touchscreen. It moves on its own. Tap the screen to change the background,
or send it a pose over Wi-Fi.

[Parts & tools](#parts-and-tools) · [Print the case](#1-print-the-case) ·
[Flash & test](#2-flash-and-test-the-board) · [Build](#3-build-the-case) ·
[Use](#4-use-your-vitruve) · [Troubleshooting](#troubleshooting)

## Before you start

This guide uses the
[Waveshare ESP32-S3-Touch-LCD-2.8C](https://www.waveshare.com/product/esp32-s3-touch-lcd-2.8c.htm).
It already has a 2.8-inch (480 × 480) round touchscreen and runs on USB
power, so no wiring or soldering is needed for the screen. The 3D-printed
case and stand are optional — you can run it on the bare board.

> **Check the fit first:** The four case STL files are included, but the two
> test gauges mentioned in the V2.1 guide are not. This case hasn't been
> physically test-built yet, so check all gaps, screws, and cable bends on
> your own parts before closing it up.

Follow the
[V2.1 printing and assembly guide](docs/Printing%20%26%20Assembly%20Guide%20%E2%80%94%20V2.1%20%28English%29.pdf)
for exact drawings. The
[illustrated tutorial](docs/Illustrated%20Assembly%20Tutorial%20%E2%80%94%20Waveshare%20ESP32-S3-Touch-LCD-2.8C%20-%20V2.0%20%28English%29.pdf)
is still useful for the general steps, but it shows an older V1 design,
**not** V2/V2.1. If you already printed V2, only the front bezel needs a
reprint for V2.1.

## Parts and tools

### Shopping list

| Qty | Part | Notes |
|---|---|---|
| 1 | [Waveshare ESP32-S3-Touch-LCD-2.8C](https://www.waveshare.com/product/esp32-s3-touch-lcd-2.8c.htm) | Must be the **2.8C** model (16 MB flash, 8 MB PSRAM). |
| 1 | [USB-C cable](https://www.amazon.com/dp/B0F87W6GZL) | For power. To flash firmware, it must support data (or use a second data cable). |
| 1 | USB power adapter | For normal use away from a computer. No battery needed. |

For the optional V2.1 case:

| Qty | Part | Purpose |
|---|---|---|
| 1 each | Front bezel, cradle, back cover, stand | Printed from the [included STL files](#1-print-the-case). |
| 2 | Test gauges (optional) | Suggested by the guide, not included here. |
| 4 | M2 × 10 mm screws | Mount the cradle to the board's metal standoffs. |
| 3 | M2 × 6 mm screws | Mount the cradle to the front bezel. |
| 4 | M2 × 8 mm screws | Close the back cover (head width ≤ 4.6 mm). |
| 7 | M2 heat-set inserts | For 3.2 mm wide × 4 mm deep holes. Test one first. |
| As needed | Soft pads | Cushion the black edge of the glass (~0.3 mm thick when pressed). |
| As needed | PLA filament | For the case and stand. |

### Tools

- Computer with [VS Code](https://code.visualstudio.com/) and the
  [PlatformIO IDE extension](https://platformio.org/install/ide?install=vscode),
  plus internet for the first download.
- 2.4 GHz Wi-Fi name and password, plus a phone or computer for setup.
- For the case: a 3D printer (or print service), small M2 screwdriver,
  soldering iron with an insert tip, and a deburring tool.

Keep the board away from hot inserts while they cool. Unplug the board
while assembling, and never press on the screen glass.

## 1. Print the case

Skip this section and [Build](#3-build-the-case) if you use the bare board.

1. Grab the four STL files:
   - [Front bezel](docs/models/front%20V2.1.stl)
   - [Cradle](docs/models/cradle%20V2.1.stl)
   - [Back cover](docs/models/cover%20V2.1.stl)
   - [Stand](docs/models/stand%20V2.1.stl)

   Don't use the original Micro Radar case — it's for a smaller board.
2. The guide suggests printing two test gauges first, but they aren't
   included. If you don't have them, carefully check glass clearance, hole
   alignment, your cable, and one heat-set insert in scrap plastic first.
3. Print each part separately in millimeters at 100% scale. Recommended:
   PLA, 0.4 mm nozzle, 0.20 mm layers, 3 walls, 15–20% infill.
4. Orientation:
   - **Front bezel (V2.1):** outer face down, no supports under its four
     cover standoffs.
   - **Cradle:** flat back down, board supports up.
   - **Back cover & stand:** flat side down.
5. Clean up edges, then dry-fit with the board and cable. Make sure the
   cradle clears the standoffs and the glass sits flat without bending.

The closed case is about 110 × 110 × 36.4 mm. If something doesn't fit,
don't force it.

## 2. Flash and test the board

Test the board **before** putting it in the case, while the ports and
buttons are easy to reach.

### Install the firmware

1. Clone or download this repo and open the folder in VS Code with
   PlatformIO installed. On the first build, PlatformIO downloads the ESP32
   platform, LovyanGFX, and WiFiManager. (NanoSVG is already in the repo.)
2. Plug in a USB-C **data** cable. The board has two ports: use the
   **USB-to-UART** port for flashing and logs (see the
   [Waveshare wiki](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8C)
   to tell them apart).
3. Select the `esp32-s3-devkitc-1` environment if asked. Click **Build**
   (✓), then **Upload** (→).
4. If it doesn't start, press **RESET**. To view boot logs, open the
   PlatformIO serial monitor at **115200 baud** on the USB-to-UART port.

### Connect to Wi-Fi

1. On first boot, the screen shows a Wi-Fi hotspot named **Vitruve-Setup**.
2. Join `Vitruve-Setup` on your phone or computer. If the setup page
   doesn't pop up, open [http://192.168.4.1](http://192.168.4.1).
3. Pick your **2.4 GHz** Wi-Fi, enter the password, and save. Wait a moment
   for it to connect, then switch your phone or computer back to that same
   network.
4. The figure appears and starts moving. Tap the screen to cycle through
   six backgrounds: white, pink, mint, sky blue, lavender, and buttercream.

After setup, the board reconnects on its own at boot. No account or
external API is needed.

## 3. Build the case

Use these steps for the V2.1 case after testing the board. See the
[V2.1 guide](docs/Printing%20%26%20Assembly%20Guide%20%E2%80%94%20V2.1%20%28English%29.pdf)
for drawings. Unplug the board first.

1. **Prep the bezel.** Clean the holes, then press all seven M2 inserts
   straight into the empty front bezel (four for the cover, three for the
   cradle). Let them cool fully.
2. **Mount the board on the cradle.** Point both USB ports down. Line up
   the board's four metal standoffs with the cradle and fasten them with
   the four M2 × 10 mm screws. Tighten gently so they don't bottom out or
   hit any parts.
3. **Seat the display.** Put soft pads on the bezel's inner lip under the
   black border of the glass (not the screen area). Line up the cradle's
   four notches with the cover standoffs and lower it straight in from the
   back. The glass should sit centered and loose.
4. **Secure the cradle.** From the back, add the three M2 × 6 mm screws at
   the top-left, top-right, and bottom-right holes. Tighten evenly.
5. **Test the cable.** Plug in your compact or right-angle USB-C cable,
   route it behind the cradle to the bottom exit, and test-fit the back
   cover. Make sure nothing is pinched. (The guide's reference plug is
   11.2 × 7.8 × 3.5 mm with a 5 × 1 mm flat cable.) Power on to verify the
   screen and touch still work, then unplug.
6. **Close and stand.** Fasten the back cover with the four M2 × 8 mm
   screws without pinching the cable. Attach the stand, check stability,
   plug in, and do one last screen and touch test.

## 4. Use your Vitruve

Plug it into USB. After it joins Wi-Fi, the figure moves on its own. Tap
anywhere to change the background color.

### Send a pose from a computer

The board runs a local HTTP API at `vitruve.local` on port **4040**. If
`vitruve.local` doesn't work, use the board's IP address from your router.

Quick check in a browser: `http://vitruve.local:4040/health` should return
`{"health":"ok"}`.

With [Node.js](https://nodejs.org/) 18+, run from this repo folder:

```bash
# List named poses
node scripts/vitruve.js --list

# Send a named pose
node scripts/vitruve.js disco

# Use an IP address if vitruve.local doesn't work
node scripts/vitruve.js dab 192.168.1.42

# Set single limbs
node scripts/vitruve.js --custom --left-arm 90 --right-leg 180
```

Replace `192.168.1.42` with your board's IP, or set `VITRUVE_HOST` to skip
typing it each time.

**The first pose command stops auto-animation.** Further commands update
the pose. Press reset or unplug to start animating again. Tapping to change
colors still works.

### HTTP API

Send a `POST` to `/vitruve` with any of `left-arm`, `right-arm`, `left-leg`,
or `right-leg` as query params or form fields:

```bash
curl -X POST \
  'http://vitruve.local:4040/vitruve?left-arm=90&right-arm=270&left-leg=345&right-leg=15'
```

Response:

```json
{"left-arm":90,"right-arm":270,"left-leg":345,"right-leg":15}
```

Angles are in degrees (0–360, rounded to the nearest 15°), clockwise around
each shoulder or hip. Left and right are the **figure's** own sides. Any
limb you leave out keeps its last manual angle (starting at 0).

There is no login or encryption — only use this on a trusted home network,
and don't open port 4040 to the internet.

## Troubleshooting

- **Upload port missing or busy:** Check that your cable carries data, pick
  the board's port in PlatformIO, and close other serial monitors. Try the
  USB-to-UART port and check the
  [Waveshare wiki](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8C)
  for drivers. If it still fails, hold **BOOT**, tap **RESET**, release
  **BOOT**, and upload again.
- **No `Vitruve-Setup` hotspot:** Wait a bit and refresh your Wi-Fi list.
  It may have already joined a saved network.
- **Setup page won't open:** Join `Vitruve-Setup` and go to
  `http://192.168.4.1` directly. Make sure your Wi-Fi is 2.4 GHz and the
  password is right.
- **Black screen or no figure:** Check power and cable, press RESET, and
  make sure Wi-Fi setup finished. Check serial logs at 115200 baud on the
  USB-to-UART port, and confirm you have the 2.8C board.
- **`vitruve.local` doesn't work:** Make sure both devices are on the same
  network, then use the board's IP (look for `vitruve` in your router).
- **Case or cable doesn't fit:** Stop and dry-fit again. Check inserts,
  glass gaps, screw lengths, and cable bend — don't force parts together.

## Project files

- [`src/main.cpp`](src/main.cpp): boot, Wi-Fi, animation, and touch.
- [`src/figure.cpp`](src/figure.cpp): SVG drawing and limb movement.
- [`src/ApiServer.cpp`](src/ApiServer.cpp): local HTTP API.
- [`assets/vitruve-animated-2.svg`](assets/vitruve-animated-2.svg): source
  art ([`include/vitruve_svg.h`](include/vitruve_svg.h) is the copy built
  into the firmware).
- [`platformio.ini`](platformio.ini): build config.

Inspired by the build guide for
[Micro Radar](https://github.com/AnthonySturdy/micro-radar).
