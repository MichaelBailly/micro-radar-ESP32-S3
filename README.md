<h1 align=center>
  📡 Micro Radar 2
</h1>
<h6 align=center>
  a tiny open-source flight radar for your desk — now bigger
</h6>
<p align=center>
  <a href="#about">ABOUT</a> - <a href="#prerequisites">PREREQUISITES</a> - <a href="#usage">USAGE</a> - <a href="#faq">FAQ</a>
</p>

## About

This is a port of the original [Micro Radar](../micro-radar) to the [Waveshare ESP32-S3 Touch LCD 2.8C](https://www.waveshare.com/product/esp32-s3-touch-lcd-2.8c.htm): a 2.8" round 480×480 IPS display (ST7701) with an ESP32-S3. It shows the exact same information as the original 240×240 build — a radar sweep, rings, and tracked aircraft with callsign, speed and altitude — just rendered at double the resolution.

Compared to the original project:

- **Screen**: 240×240 GC9A01 (SPI) → 480×480 ST7701 (RGB parallel + 3-wire SPI init), so the same UI is drawn 2× bigger
- **MCU**: ESP32-C3 → ESP32-S3 (with octal PSRAM, used for the framebuffers)
- **Enclosure**: the original `hardware/` files don't fit this board and are not included — it's a bare dev board for now

## Prerequisites

### Shopping List

- [ ] [Waveshare ESP32-S3 Touch LCD 2.8C](https://www.waveshare.com/product/esp32-s3-touch-lcd-2.8c.htm)
- [ ] A USB-C cable with data lines (some cables are charge-only)

No soldering, no assembly: the screen is integrated into the board.

### Accounts / API

This project uses OpenSky's API for retrieving flight data.

I highly recommend making an account, as it's free, and allows the radar to make many more requests per day (400 -> 4000), which makes the live view much more accurate. However, it isn't necessary if you prefer.

You can sign up [here](https://opensky-network.org), or search "OpenSky".

Further info on what to do with the account is in the usage section.

## Usage

### Flashing the Firmware

You'll need [VS Code](https://code.visualstudio.com/) with the [PlatformIO IDE extension](https://marketplace.visualstudio.com/items?itemName=platformio.platformio-ide) installed. Once installed, restart VS Code, open the repository folder, and dependencies will pull in automatically.

Plug the board in via its **USB** port (the one wired to the ESP32-S3's native USB, not the UART port), then hit the upload button (→) in the bottom status bar. If the board doesn't reboot with the new firmware automatically, hold the BOOT button and press RESET once, then release BOOT.

If it won't upload, try:

- Disconnect and reconnect the USB cable
- Check that your cable supports data transfer (some USB-C cables are charge-only)
- Try the other USB-C port on the board, and a different USB port on your computer

Read more about PlatformIO [here](https://docs.platformio.org/en/latest/).

### First Boot

On first boot, the radar broadcasts a WiFi hotspot called `MicroRadar-Setup`. Connect to it from your phone or laptop and a configuration page will appear automatically (or go to your browser if it doesn't). Enter your WiFi credentials and hit save. The board will restart and connect to your network.

If the hotspot doesn't appear straight away, give it a moment. If it still hasn't appeared after 30 seconds, exit the WiFi settings on your device and go back in to force a refresh. It'll usually show up then.

### Configuration

Once connected to your network, the radar config is accessible at [http://microradar.local](http://microradar.local) from any device on the same network.

Here you can set:

- **Location** (latitude and longitude): the centre point of your radar
- **Radar radius**: how wide the scan extends (in degrees, 2 degrees is the limit to avoid rate limiting)
- **Display options**: toggle visual elements
- **OpenSky credentials**: your client ID and secret (if you've made an account - again, highly recommend!)

If you've made an OpenSky account (which I highly recommend), you can find your credentials under your account settings at opensky-network.org. With authentication, you get 4000 requests per day instead of 400, making the live view much more accurate. Read more about the API [here](https://opensky-network.org).

This configuration page is accessible anytime the device is connected to WiFi, so you can tweak settings whenever you want.

That's it! Once you've configured everything, you should see a live view of all flights over your location. Enjoy :)

## FAQ

> the port is busy or doesn't exist

Restart VS Code *after* plugging in the device. If VS Code was already open, it may default to a stale port from before the device was connected.

If that doesn't work, look for the button with a small "Plug" icon on VS Code's bottom bar (it might say "auto" or similar). Click it and select the option that shows your device's name. Make sure you're using the board's native **USB** port, not the UART port.
<br/><br/>

> the screen stays black after flashing

Hold BOOT, press RESET once, release BOOT, and re-upload. If it still stays black, open the serial monitor — the firmware logs bring-up progress there.
<br/><br/>

> `ModuleNotFoundError: No module named 'intelhex'` when building

This appears to be a Windows-specific issue. Either of these should fix it:

**Option A:**
1. Open the PlatformIO terminal (PlatformIO sidebar → Miscellaneous → PlatformIO Core CLI)
2. Run `pip install intelhex`
3. Rebuild

**Option B:**
1. Open a new terminal in VS Code (Terminal → New Terminal)
2. Run `python -m pip install intelhex`
3. Rebuild

## Notes

> Ported from the original [Micro Radar](../micro-radar), built with ♥︎ in London
