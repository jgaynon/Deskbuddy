# Deskbuddy Setup Guide

This guide explains how to install and upload the Deskbuddy software to a compatible ESP32 touchscreen board using **Arduino IDE**.


## What You Need

Before you begin, make sure you have:

- A compatible ESP32 touchscreen board
- A USB cable with data support (only needed for the first upload)
- Arduino IDE installed
- Access to a 2.4 GHz WiFi network
- A phone or laptop to enter the WiFi details on first boot
- The Deskbuddy source code

## 1. Install ESP32 Board Support

Deskbuddy is built for ESP32, so you first need to install the ESP32 board package in Arduino IDE.

1. Open **Arduino IDE**
2. Go to **Tools > Board > Boards Manager**
3. Search for `ESP32`
4. Install **ESP32 by Espressif Systems**

After installation, select the board that best matches your hardware under:

**Tools > Board**

If you are unsure which profile to use, start with the closest ESP32 option and adjust if needed.

## 2. Install Required Libraries

Open:

**Sketch > Include Library > Manage Libraries**

Install these libraries:

- `TFT_eSPI`
- `ArduinoJson`
- `XPT2046_Touchscreen`
- `WiFiManager` (by tzapu), which runs the WiFi setup portal

The following are normally included automatically with the ESP32 board package:

- `WiFi`
- `HTTPClient`
- `WiFiClientSecure`
- `WebServer`
- `Preferences`
- `SPI`
- `ArduinoOTA`
- `ESPmDNS`
- `Update`

## 3. Configure TFT_eSPI

This is the most important step for getting the display to work correctly.

Deskbuddy uses the **TFT_eSPI** library, and you will most likely need to replace or edit the `User_Setup` file inside the TFT_eSPI library folder so it matches your display.

If the TFT_eSPI setup is wrong, you may see problems like:

- A black or white screen
- Wrong colors
- Incorrect rotation
- No visible output
- Touch and display not matching properly

### What to do

Find the TFT_eSPI library folder on your computer and locate:

`User_Setup.h`

Then either:

- Replace it with a working setup for your display
- Or edit the driver and pin settings manually

If you are using a specific ESP32 touchscreen board variant, it is a good idea to keep a backup of your working `User_Setup.h`.

## 4. Open the Deskbuddy Code

Open the Deskbuddy project in Arduino IDE.

For the public version, use:

- [desk_buddy_github.cpp]

If you rename the file or convert it to an `.ino`, that is also fine as long as the project builds correctly in Arduino IDE.

## 5. WiFi Credentials (nothing to edit)

You no longer put your WiFi name and password in the code. Deskbuddy asks for them on first boot (see step 8), and they are stored on the device.

## 6. Select the Correct Board, Partition Scheme and Port

In Arduino IDE:

- Select the correct **ESP32 board** (for the "Cheap Yellow Display" boards, **ESP32 Dev Module** works)
- Under **Tools > Partition Scheme**, choose **Minimal SPIFFS (1.9MB APP with OTA)**. Firmware updates over WiFi need a scheme with "OTA" in its name, and this one leaves room for the app to grow.
- Select the correct **COM port**

You can find the port under:

**Tools > Port**

If no port appears:

- Reconnect the board
- Try another USB cable
- Make sure the cable supports data, not only charging

## 7. Upload the Code

Once everything is configured:

1. Connect the ESP32 board by USB
2. Click **Upload**
3. Wait for the sketch to compile and flash

On some ESP32 boards, you may need to hold the **BOOT** button during upload if flashing does not start automatically.

## 8. First Boot and WiFi Setup

On the first boot, Deskbuddy has no WiFi saved, so it opens its own setup network. The screen shows these steps:

1. On your phone or laptop, join the WiFi network **Deskbuddy-Setup**
2. A setup page should open by itself. If it does not, open **http://192.168.4.1** in a browser
3. Pick your WiFi network, enter its password and press **Save**

Deskbuddy then connects, syncs the time, fetches the weather and starts its web interface. If nobody uses the setup network for 3 minutes, it closes and Deskbuddy starts without WiFi.

Later boots connect to the saved network straight away. If that network is unavailable (for example, the router is still starting after a power cut), Deskbuddy starts anyway and keeps retrying every minute.

### Changing WiFi network later

- **From the device:** open the **Status** page. When WiFi is not connected, the IP card says *Tap here for WiFi setup*. Tap it to open the setup network again.
- **From the browser:** in the web interface, open **Network and updates** and press **Forget WiFi and restart**. Deskbuddy restarts into setup mode.

While the setup network is open, the rest of Deskbuddy is paused until you save a network or it times out.

You can also open the Serial Monitor to check boot messages:

**Tools > Serial Monitor**

The local IP address is printed there once WiFi connects.

## 9. Open the Web Interface

Once the ESP32 is connected to your network, open **http://deskbuddy.local** in your browser. If that name does not work on your network, use the IP address shown on the Status page.

From the browser interface, you can adjust things like:

- Accent colors and theme
- Text colors
- Date format, and 12-hour or 24-hour clock
- Time zone
- Timer presets
- Weather location
- Notes
- Nickname
- Alert behavior

This makes it easy to personalize the device without editing the code every time.

## 10. Firmware Updates Over WiFi (OTA)

After the first USB upload, you can install new versions without a cable. Updates are **off** until you set a device password.

### Set a device password

1. In the web interface, open **Network and updates**
2. Under **Device password**, enter a password of at least 8 characters twice and press **Save password**

The same password protects **Forget WiFi**. To change or remove it later, you need the current one.

### Option A: upload from the browser

1. In Arduino IDE, choose **Sketch > Export Compiled Binary**. The `.bin` file is saved in a `build` folder next to the sketch
2. In the web interface, press **Upload firmware (.bin)** (or open `http://deskbuddy.local/update`)
3. Log in with username **admin** and your device password
4. Choose the `.bin` file and press **Upload and install**

Deskbuddy shows the progress on screen and restarts when it is done. Your settings and WiFi are kept.

### Option C: install automatically when a new build appears

The usage script from section 11 can also install firmware for you. Add `--firmware` with the path of a `.bin` file:

```
python tools/deskbuddy_usage.py push --host deskbuddy.local --watch 60 --firmware firmware/deskbuddy.bin
```

Whenever that file changes, the script uploads it to Deskbuddy and waits for it to restart. It needs the device password in the `DESKBUDDY_PASSWORD` environment variable. The first file it sees is assumed to be installed already. Each attempt is recorded in `~/.deskbuddy/firmware_status.json`, and `http://deskbuddy.local/api/info` shows which build is running.

### If an update goes wrong

A new firmware has to rejoin WiFi and stay up for 30 seconds before Deskbuddy keeps it. If it crashes or restarts before then, Deskbuddy goes back to the previous firmware by itself. Until it is confirmed, `/api/info` shows `"ota_state":"pending"`. A firmware that hangs without restarting isn't caught, so unplug it once to trigger the rollback.

### Option B: upload straight from Arduino IDE

1. Make sure your computer and Deskbuddy are on the same network
2. Under **Tools > Port**, pick the network port named **deskbuddy** (it can take a minute to appear)
3. Click **Upload** and enter your device password when asked

## 11. AI Usage Widget (Claude and ChatGPT)

The **AI usage** Home widget shows how much of your Claude and ChatGPT plan limits you have used. Each service has a bar for the 5-hour window and a thinner bar for the weekly window. The bar turns yellow at 70% and red at 90%.

Deskbuddy can't look these numbers up by itself, so a small script on your PC sends them: [tools/deskbuddy_usage.py](tools/deskbuddy_usage.py). It only needs Python 3.

**None of these sources are official APIs.** They're what other usage monitors use, and they may change or stop working without notice.

- **Claude:** the script asks Anthropic's usage endpoint, which gives the same numbers as **Settings > Usage** in the Claude apps and covers all your Claude use, desktop apps included. It borrows the login that the Claude Code terminal app saves in `~/.claude/.credentials.json`, read-only. That login expires after about an hour unless Claude Code renews it, and the script deliberately doesn't renew it itself: renewing from outside logs Claude Code out. **So the Claude numbers only update while that login is fresh**, which means running `claude` in a terminal now and then. The script checks at most every 3 minutes, because the endpoint blocks frequent checks
- **ChatGPT:** the script asks the Codex app's built-in local server for your plan's Codex limits, using Codex's own login (the script never sees it). This shows Codex limits only: ChatGPT chat limits aren't available anywhere. If the Codex app isn't installed, it falls back to Codex logs in `~/.codex/sessions`

Nothing is sent to Deskbuddy except the percentages.

### Setup

1. In the Deskbuddy web interface, pick **AI usage** for one of the Home slots under **Widget Customization**
2. For Claude, install the [Claude Code terminal app](https://code.claude.com) and run `claude` once to log in
3. Check what would be sent:

   ```
   python tools/deskbuddy_usage.py push --dry-run
   ```

4. Start sending, once a minute:

   ```
   python tools/deskbuddy_usage.py push --host deskbuddy.local --watch 60
   ```

   If you set a device password, add `--password YOURPASSWORD`, or set the `DESKBUDDY_PASSWORD` environment variable instead so it doesn't end up in your shell history

To start it automatically, create a Windows Task Scheduler task that runs at log on with `pythonw` and the same arguments.

### What the widget shows

- `--` for a service means there is no data. For Claude, the script prints why, usually that the Claude Code login expired (run `claude` to renew it)
- Optional: if you use Claude Code in a terminal, it can also feed the widget through its status line. Add `"statusLine": {"type": "command", "command": "python C:/path/to/tools/deskbuddy_usage.py statusline"}` to `~/.claude/settings.json`. The script uses whichever reading is newer
- When a window's reset time passes, it drops to 0% until you use that service again
- **AI usage (old)** with dimmed values means nothing has arrived for 15 minutes: check that the push script is running
- You can also send your own numbers: `POST /api/usage` with `{"rows":[{"label":"Name","percent":50,"percent2":20}]}`. `GET /api/usage` shows what Deskbuddy has

## 12. Troubleshooting

### The display stays black or white

- Check the TFT_eSPI `User_Setup.h`
- Confirm the correct display driver is selected
- Verify that the board is receiving power

### The display works, but colors or rotation are wrong

- Check the TFT_eSPI configuration
- Verify display driver and pin mapping
- Confirm rotation settings in the code

### Touch does not work correctly

- Check touch wiring and controller support
- Verify rotation and calibration values

### Compile error: 'VSPI_HOST' was not declared

- ESP32 board package 4.x removed a name that TFT_eSPI 2.5.x still uses. The `User_Setup.h` in this repo includes a fix: make sure it is the one inside your TFT_eSPI library folder

### Upload fails

- Make sure the correct COM port is selected
- Try another USB cable, and plug it straight into the PC rather than a hub
- Hold the **BOOT** button during upload if needed
- "Wrong boot mode detected (0x13)" means the board didn't enter download mode by itself. Hold **BOOT**, tap **RST**, release **BOOT**, then upload. Once Deskbuddy is running, use WiFi updates (section 10) instead

### WiFi does not connect

- Open the setup network again from the Status page and re-enter the password
- Make sure the network is in range. The ESP32 only supports 2.4 GHz WiFi, not 5 GHz
- Check the Serial Monitor for connection messages

### The Deskbuddy-Setup page does not open

- Some phones stay on mobile data when a WiFi network has no internet. Turn mobile data off, or open **http://192.168.4.1** by hand

### Firmware update fails or the network port does not appear

- Make sure a device password is set (updates are off without one)
- Check that the partition scheme has "OTA" in its name. If the board was first flashed with a scheme without OTA, upload once more by USB with the right scheme
- "Not enough space" means the firmware is bigger than the app partition. Use **Minimal SPIFFS (1.9MB APP with OTA)**
- If **deskbuddy.local** does not resolve, use the IP address from the Status page instead

### Time or weather does not update

- Confirm WiFi is connected
- Check that the location values are valid
- Verify that API requests are not being blocked

## Final Notes

Deskbuddy is designed to be easy to customize, but exact setup details may vary depending on your ESP32 touchscreen board version.

For most users, the **TFT_eSPI `User_Setup.h` configuration is the most important part** of the installation.

Once that is correct, the rest of the setup is usually straightforward.
