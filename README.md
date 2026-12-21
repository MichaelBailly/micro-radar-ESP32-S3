# Vitruve

An animated Vitruvian figure for your desk, built with a round touchscreen
and an ESP32-S3. Its arms and legs move automatically; tap the screen to
change the background or send it a pose over Wi-Fi.

[Parts & tools](#parts-and-tools) · [Print the enclosure](#1-print-the-enclosure) ·
[Flash & test](#2-flash-and-test-the-board) · [Assembly](#3-assemble-the-enclosure) ·
[Use](#4-use-your-vitruve) · [Troubleshooting](#troubleshooting)

## Before you start

This guide covers a USB-powered device using the
[Waveshare ESP32-S3-Touch-LCD-2.8C](https://www.waveshare.com/product/esp32-s3-touch-lcd-2.8c.htm):
the board already has a 2.8-inch, 480 × 480 round touchscreen, so there is
no display wiring or electronic soldering to do. The printed enclosure and
stand are optional; you can also run the firmware on the bare board.

> **Check the fit:** The four enclosure STL files are included, but the two
> test gauges referenced by the V2.1 guide are not. The guide says physical
> prototype validation is still required: check all clearances, fasteners
> and cable routing on your own board and prints before final assembly.

The [V2.1 printing and assembly guide](docs/Printing%20%26%20Assembly%20Guide%20%E2%80%94%20V2.1%20%28English%29.pdf)
is the reference for the steps below. The
[illustrated tutorial](docs/Illustrated%20Assembly%20Tutorial%20%E2%80%94%20Waveshare%20ESP32-S3-Touch-LCD-2.8C%20-%20V2.0%20%28English%29.pdf)
shows the general assembly, but depicts an earlier V1 design, **not** the
V2/V2.1 revisions. If you already have the V2 parts, the V2.1 guide says
only the front bezel needs reprinting.

## Parts and tools

### Shopping list

| Quantity | Part | Notes |
|---|---|---|
| 1 | [Waveshare ESP32-S3-Touch-LCD-2.8C](https://www.waveshare.com/product/esp32-s3-touch-lcd-2.8c.htm) | Use the **2.8C** model, with 16 MB flash and 8 MB PSRAM. |
| 1 | [USB-C cable](https://www.amazon.com/dp/B0F87W6GZL) | For powering the board. To flash firmware, confirm it supports data or use a separate USB-C data cable. |
| 1 | USB power supply | For powering the finished device away from a computer; no battery is required. |

For the optional V2.1 enclosure, also gather:

| Quantity | Part | Purpose |
|---|---|---|
| 1 each | Printed front bezel, cradle, back cover and stand | Use the [supplied STL files](#1-print-the-enclosure). |
| 2 | Printed test gauges, if available | The guide recommends them for checking clearances; their files are not included. |
| 4 | M2 × 10 mm screws | Attach the cradle to the board's metal standoffs. |
| 3 | M2 × 6 mm screws | Attach the cradle to the front bezel. |
| 4 | M2 × 8 mm screws | Attach the back cover; heads no wider than 4.6 mm. |
| 7 | M2 heat-set inserts | For nominal 3.2 mm diameter, 4 mm deep pockets; test the fit first. |
| As needed | Soft pads | Support the black edge of the glass, approximately 0.3 mm thick when compressed. |
| As needed | PLA filament | For the enclosure, stand and test gauges. |

### Tools and other requirements

- Computer with [VS Code](https://code.visualstudio.com/) and the
  [PlatformIO IDE extension](https://platformio.org/install/ide?install=vscode),
  plus internet access for the initial tool and library downloads.
- A 2.4 GHz Wi-Fi network and its password, plus a phone or computer for
  Wi-Fi setup.
- For the enclosure: a 3D printer and slicer (or a printing service), a
  small M2 screwdriver, a soldering iron with a suitable heat-set insert tip,
  and a deburring tool.

Keep the board away from hot inserts while they cool. Work with the board
unplugged during mechanical assembly and do not press on the LCD glass.

## 1. Print the enclosure

Skip this section and [assembly](#3-assemble-the-enclosure) if you are using
the bare board.

1. Download these four STL files:
   - [Front bezel](docs/models/front%20V2.1.stl)
   - [Cradle](docs/models/cradle%20V2.1.stl)
   - [Back cover](docs/models/cover%20V2.1.stl)
   - [Stand](docs/models/stand%20V2.1.stl)

   Do not substitute the original Micro Radar's smaller-board enclosure.
2. The guide recommends printing two test gauges first to check glass
   clearance and mounting-hole alignment, but the gauge files are not
   included. If you have the matching gauges, print and test them before the
   full parts. Otherwise, check these fits carefully against the actual board
   when dry-fitting the printed parts. Test an insert in a scrap pocket and
   check your cable; adjust the design or print as necessary.
3. Print the four enclosure parts separately, in millimeters at 100% scale.
   The guide recommends PLA, a 0.4 mm nozzle, 0.20 mm layers, 3 perimeters
   and 15–20% infill.
4. Orient the **V2.1** front bezel outer-face-down, with no supports under
   its four cover standoffs. Print the cradle flat-back-down with the board
   supports facing up; print the cover and stand with their flat faces on the
   build plate.
5. Deburr the openings and dry-fit the printed parts with the board and
   cable. Check that the cradle slides past the cover standoffs and that the
   glass seats freely, without flexing.

The guide specifies a closed enclosure of approximately 110 × 110 ×
36.4 mm. Its clearance checks are not a substitute for testing the physical
parts; do not force the board or fasteners if anything does not fit.

## 2. Flash and test the board

Test the board **before closing the enclosure**, while its ports and buttons
are accessible.

### Install the firmware

1. Download or clone this repository to your computer.
2. Install VS Code and its PlatformIO IDE extension, then open the repository
   folder in VS Code. PlatformIO will download the ESP32 platform and the
   LovyanGFX and WiFiManager libraries on the first build; NanoSVG is
   included in the repository.
3. Connect the board to the computer with a USB-C **data** cable. The board
   has both USB and USB-to-UART ports. The USB-to-UART port supports flashing
   and serial debugging; see the
   [Waveshare board guide](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8C)
   to identify the ports.
4. In PlatformIO, select the `esp32-s3-devkitc-1` environment if prompted.
   Click **Build** (✓), then **Upload** (→). Wait for the upload to finish.
5. If the board does not start the firmware, press **RESET**. For boot logs,
   use the USB-to-UART port and open the PlatformIO serial monitor at
   **115200 baud**.

### Connect to Wi-Fi

1. On first boot, the screen shows a connection message and, when Wi-Fi setup
   is needed, the hotspot name **Vitruve-Setup**.
2. On your phone or computer, connect to `Vitruve-Setup`. Open the captive
   portal if prompted; if it does not appear, browse to
   [http://192.168.4.1](http://192.168.4.1).
3. Choose your **2.4 GHz** Wi-Fi network, enter its password and save. Allow
   the device time to connect. Reconnect your phone or computer to the same
   local network.
4. Once connected, the figure should appear and its arms and legs should
   animate. Tap the screen: the white background should change to pink.
   Further taps cycle through mint, sky blue, lavender, buttercream and back
   to white.

The firmware attempts to reconnect using saved Wi-Fi credentials on later
boots. The figure starts after the Wi-Fi setup/connection step. No flight
data account or external API is needed.

## 3. Assemble the enclosure

Follow these steps for the **V2.1** enclosure after printing and testing the
board. Refer to the [V2.1 guide](docs/Printing%20%26%20Assembly%20Guide%20%E2%80%94%20V2.1%20%28English%29.pdf)
for its drawings. Unplug the board before handling it.

1. **Prepare the bezel.** Clean the openings and insert pockets. Heat-set
   all seven M2 inserts straight into the empty front bezel: four for the
   back cover and three for the cradle. Let them cool completely before
   bringing the board near them.
2. **Mount the board on the cradle.** Orient both USB ports downward. Align
   the cradle with the four metal standoffs on the back of the board and
   use the four M2 × 10 mm screws. Tighten gradually; check engagement and
   ensure the screws do not bottom out or press on components.
3. **Seat the display.** Place soft pads on the bezel's inner lip to support
   the black border of the glass, not the active panel. Align the cradle's
   four side notches with the cover standoffs and lower the board and cradle
   straight into the bezel from the rear. The glass should sit centered and
   freely, without pressure or flexing.
4. **Secure the cradle.** From the rear, fasten the top-left, top-right and
   bottom-right cradle mounting points with the three M2 × 6 mm screws.
   Tighten progressively without stressing the glass.
5. **Route and test the cable.** Connect the compact or right-angle USB-C
   cable, route it behind the cradle toward the bottom exit, and dry-fit the
   back cover. Check that the plug is fully seated, the cable can bend
   freely and nothing is pinched. The guide's reference plug measures
   11.2 × 7.8 × 3.5 mm with a 5 × 1 mm ribbon; check your actual cable.
   Power the board and verify the display and touch still work, then unplug
   it before closing.
6. **Close and stand.** Fit the back cover with the four M2 × 8 mm screws,
   checking the cable as you tighten. Attach the stand, check stability,
   reconnect power and perform a final display and touch test.

## 4. Use your Vitruve

Power the device by USB. Once it connects to Wi-Fi, the figure animates
automatically. Tap anywhere on the display to cycle its six background
colors.

### Choose a pose from a computer

The device also offers an HTTP API on your local network. Its mDNS address
is `vitruve.local`, on port **4040**. If mDNS does not work on your network,
use the device's IP address from your router's connected-device list instead.

To check the connection, open `http://vitruve.local:4040/health` in a
browser on the same network. It should return `{"health":"ok"}`.

To send a pose, install [Node.js](https://nodejs.org/) 18 or later and run
these commands from the repository folder:

```bash
# See the available named poses
node scripts/vitruve.js --list

# Send a named pose
node scripts/vitruve.js disco

# If vitruve.local is unavailable, use your device's IP address
node scripts/vitruve.js dab 192.168.1.42

# Set individual limbs
node scripts/vitruve.js --custom --left-arm 90 --right-leg 180
```

Replace `192.168.1.42` with your own device's IP. You can also set the
`VITRUVE_HOST` environment variable instead of supplying the host each time.

**The first pose request stops automatic animation.** Further requests
change the pose; reset or power-cycle the board to restore animation.
Touch color changes continue to work in manual mode.

### HTTP API

Send a `POST` to `/vitruve` with any of `left-arm`, `right-arm`, `left-leg`
and `right-leg` as query parameters or form fields:

```bash
curl -X POST \
  'http://vitruve.local:4040/vitruve?left-arm=90&right-arm=270&left-leg=345&right-leg=15'
```

The response contains the four applied angles:

```json
{"left-arm":90,"right-arm":270,"left-leg":345,"right-leg":15}
```

Angles are in degrees, wrapped around 360 and rounded to the nearest
15 degrees. They rotate clockwise in screen coordinates around each shoulder
or hip. Left and right refer to the figure's anatomical sides. Omitted
limbs retain their last **manual** values, initially zero.

The API has no authentication or encryption; use it only on a trusted
network and do not expose port 4040 to the internet.

## Troubleshooting

- **Upload port missing or busy:** Check the data cable and select the board's
  serial port in PlatformIO. Close any other serial monitor. Try the
  USB-to-UART port and consult the
  [Waveshare guide](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8C)
  for drivers. If needed, hold **BOOT**, press **RESET**, release **BOOT**,
  then retry the upload.
- **Setup hotspot is missing:** Wait for the connection attempt to finish
  and refresh your phone's Wi-Fi list. The board may already have connected
  using saved credentials.
- **Setup page does not open:** Connect to `Vitruve-Setup` and visit
  `http://192.168.4.1` manually. Check that the selected network is 2.4 GHz
  and the password is correct.
- **Screen stays black or the figure never appears:** Check power and the
  USB cable, press RESET and confirm Wi-Fi setup completed. Use the
  USB-to-UART port and the serial monitor at 115200 baud to inspect boot
  messages; check that the correct 2.8C board was used.
- **`vitruve.local` does not resolve:** Ensure both devices are on the same
  network and try the board's IP address instead. Check your router's
  connected-device list for a device named `vitruve`.
- **Display or cable does not fit:** Stop and dry-fit again. The enclosure
  is not physically validated; check the inserts, glass clearance, screw
  lengths and cable bend rather than forcing parts together.

## Project files

- [`src/main.cpp`](src/main.cpp): startup, Wi-Fi, animation and touch.
- [`src/figure.cpp`](src/figure.cpp): SVG rendering and articulated limbs.
- [`src/ApiServer.cpp`](src/ApiServer.cpp): local HTTP API.
- [`assets/vitruve-animated-2.svg`](assets/vitruve-animated-2.svg): source
  artwork; [`include/vitruve_svg.h`](include/vitruve_svg.h) embeds the SVG
  used by the firmware.
- [`platformio.ini`](platformio.ini): build configuration.

Inspired by the build guide for
[Micro Radar](https://github.com/AnthonySturdy/micro-radar).
