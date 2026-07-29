# Dual WiFi — ESP32 WiFi Configuration Manager

An ESP32 Arduino sketch that implements a dual-mode WiFi system: an **Access Point (AP) mode** for initial credential setup via a captive portal, and a **Station (STA) mode** for connecting to a saved network. It uses the ESP32's `Preferences` library to store WiFi credentials in non-volatile flash memory.

## What I Tried

This started as a simple experiment to make an ESP32 remember WiFi credentials after a power cycle. I tried saving SSID and password to flash using `Preferences`, then attempted to connect automatically on boot. If that failed (or no credentials existed), the ESP32 would fall back to AP mode and host a small web page — a minimal "captive portal" — to accept new WiFi details.

Beyond the basics, I tried adding:
- **Auto-reconnect** when the ESP32 is in STA mode and the connection drops — it waits 10 seconds, and if reconnection fails, it switches back to AP mode so you can reconfigure.
- **A connection timeout** — the initial STA attempt gives up after 7 seconds to avoid hanging indefinitely.
- **A bug workaround** — there's a leftover `shouldConnect = false` (with a comment in Bengali) after a failed connection attempt. This was to prevent the code from trying to reconnect forever with stale credentials. It needs more work, but for now it lets the user submit the form again.

## Features

- Dual WiFi modes (AP for setup, STA for normal operation)
- Credential storage in ESP32 flash memory (survives reboot)
- Auto-reconnect on connection loss
- Automatic fallback to AP mode when STA fails
- Lightweight configuration web interface
- Serial monitor logging for debugging

## Hardware Requirements

- ESP32 development board
- USB cable for programming and serial monitoring

## How to Use

1. Flash the sketch to your ESP32 using the Arduino IDE or PlatformIO.
2. Open the Serial Monitor at **115200 baud**.
3. If no credentials are saved, the ESP32 starts in AP mode as `ESP32-Config-AP` (password: `12345678`).
4. Connect your phone or laptop to that WiFi network.
5. Open a browser and go to `http://192.168.4.1`.
6. Enter your WiFi SSID and password, then click **Connect**.
7. The ESP32 saves the credentials and attempts to join your network.
8. On subsequent power-ups, it will automatically connect using the saved credentials.

## Notes

- The AP password is hardcoded as `12345678` — change it in `setup()` if needed.
- The connection timeout in the initial boot is 7 seconds; the reconnect timeout is 10 seconds.
- Bengali comments in the code document some bug-fixing attempts — a rough diary of things that didn't quite work out yet.

## License

This project is in the public domain. See the [UNLICENSE](UNLICENSE) file for details.

