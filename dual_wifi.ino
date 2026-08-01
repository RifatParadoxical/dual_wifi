#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <DNSServer.h>

WebServer server(80);
DNSServer dnsServer;
Preferences preferences;

String ssid = "";
String password = "";
bool wifiCredentials = false;
bool bulbState = false;

// ==================== STATE MACHINE ====================
enum SystemState {
  STATE_IDLE,
  STATE_SCANNING,
  STATE_CONNECTING,
  STATE_CONNECTED
};

SystemState currentState = STATE_IDLE;
unsigned long lastCheckTime = 0;
unsigned long stateStartTime = 0;

// ==================== TIMING CONSTANTS ====================
const unsigned long CHECK_INTERVAL = 30000;
const unsigned long CONNECT_TIMEOUT = 3000;
const unsigned long SCAN_TIMEOUT = 5000;

// ==================== DNS SERVER CONFIG ====================
const byte DNS_PORT = 53;
const char* AP_IP = "192.168.4.1";

// ==================== HTML PAGE ====================
const char loginPage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>ESP32 Control Panel</title>
  <style>
    * {
      box-sizing: border-box;
      margin: 0;
      padding: 0;
    }

    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
      background: #0f172a;
      min-height: 100vh;
      display: flex;
      align-items: center;
      justify-content: center;
      padding: 16px;
      color: #e2e8f0;
    }

    .card {
      background: #1e293b;
      max-width: 340px;
      width: 100%;
      border-radius: 20px;
      overflow: hidden;
      box-shadow: 0 25px 60px rgba(0, 0, 0, 0.5);
    }

    /* ---- Header ---- */
    .card-header {
      background: linear-gradient(135deg, #3b82f6, #8b5cf6);
      padding: 28px 24px 24px;
      text-align: center;
    }

    .card-header h1 {
      font-size: 18px;
      font-weight: 700;
      color: #fff;
      letter-spacing: 0.5px;
    }

    .card-header p {
      font-size: 12px;
      color: rgba(255, 255, 255, 0.7);
      margin-top: 6px;
    }

    /* ---- Body ---- */
    .card-body {
      padding: 24px;
    }

    /* ---- Status Bar ---- */
    .status-bar {
      padding: 10px 14px;
      border-radius: 10px;
      font-size: 12px;
      text-align: center;
      margin-bottom: 20px;
      font-weight: 500;
      line-height: 1.5;
    }

    .status-bar.ok {
      background: rgba(34, 197, 94, 0.1);
      border: 1px solid rgba(34, 197, 94, 0.25);
      color: #4ade80;
    }

    .status-bar.fail {
      background: rgba(239, 68, 68, 0.1);
      border: 1px solid rgba(239, 68, 68, 0.25);
      color: #f87171;
    }

    /* ---- Form ---- */
    .section-label {
      font-size: 11px;
      font-weight: 600;
      text-transform: uppercase;
      letter-spacing: 1.2px;
      color: #64748b;
      margin-bottom: 12px;
    }

    .input-group {
      margin-bottom: 12px;
    }

    .input-group input {
      width: 100%;
      padding: 12px 14px;
      background: #0f172a;
      border: 1px solid #334155;
      border-radius: 10px;
      color: #e2e8f0;
      font-size: 14px;
      outline: none;
      transition: border-color 0.25s, box-shadow 0.25s;
    }

    .input-group input::placeholder {
      color: #475569;
    }

    .input-group input:focus {
      border-color: #3b82f6;
      box-shadow: 0 0 0 3px rgba(59, 130, 246, 0.15);
    }

    .btn {
      width: 100%;
      padding: 12px;
      border: none;
      border-radius: 10px;
      font-size: 14px;
      font-weight: 600;
      cursor: pointer;
      transition: opacity 0.2s, transform 0.15s;
      margin-top: 4px;
    }

    .btn:active {
      transform: scale(0.98);
    }

    .btn-primary {
      background: linear-gradient(135deg, #3b82f6, #8b5cf6);
      color: #fff;
    }

    .btn-primary:hover {
      opacity: 0.9;
    }

    /* ---- Divider ---- */
    .divider {
      display: flex;
      align-items: center;
      gap: 12px;
      margin: 24px 0;
    }

    .divider::before,
    .divider::after {
      content: '';
      flex: 1;
      height: 1px;
      background: #334155;
    }

    .divider span {
      font-size: 11px;
      font-weight: 600;
      text-transform: uppercase;
      letter-spacing: 1px;
      color: #64748b;
      white-space: nowrap;
    }

    /* ---- Toggle Card ---- */
    .device-row {
      display: flex;
      align-items: center;
      justify-content: space-between;
      padding: 14px 16px;
      background: #0f172a;
      border: 1px solid #334155;
      border-radius: 12px;
      transition: border-color 0.3s;
    }

    .device-row.on {
      border-color: rgba(34, 197, 94, 0.3);
    }

    .device-left {
      display: flex;
      align-items: center;
      gap: 14px;
    }

    /* Bulb icon using pure CSS */
    .bulb-icon {
      width: 40px;
      height: 40px;
      border-radius: 10px;
      display: flex;
      align-items: center;
      justify-content: center;
      background: #1e293b;
      border: 1px solid #334155;
      transition: background 0.3s, border-color 0.3s, box-shadow 0.3s;
    }

    .bulb-icon svg {
      width: 20px;
      height: 20px;
      fill: #475569;
      transition: fill 0.3s;
    }

    .device-row.on .bulb-icon {
      background: rgba(250, 204, 21, 0.1);
      border-color: rgba(250, 204, 21, 0.3);
      box-shadow: 0 0 16px rgba(250, 204, 21, 0.15);
    }

    .device-row.on .bulb-icon svg {
      fill: #facc15;
    }

    .device-label {
      font-size: 14px;
      font-weight: 600;
      color: #e2e8f0;
    }

    .device-sub {
      font-size: 11px;
      color: #64748b;
      margin-top: 2px;
      transition: color 0.3s;
    }

    .device-row.on .device-sub {
      color: #4ade80;
    }

    /* Toggle switch */
    .switch {
      position: relative;
      width: 46px;
      height: 26px;
      flex-shrink: 0;
    }

    .switch input {
      opacity: 0;
      width: 0;
      height: 0;
      position: absolute;
    }

    .slider {
      position: absolute;
      inset: 0;
      background: #334155;
      border-radius: 26px;
      cursor: pointer;
      transition: background 0.3s cubic-bezier(0.4, 0, 0.2, 1);
    }

    .slider::before {
      content: '';
      position: absolute;
      width: 20px;
      height: 20px;
      left: 3px;
      bottom: 3px;
      background: #e2e8f0;
      border-radius: 50%;
      transition: transform 0.3s cubic-bezier(0.4, 0, 0.2, 1);
    }

    .switch input:checked + .slider {
      background: #22c55e;
    }

    .switch input:checked + .slider::before {
      transform: translateX(20px);
    }
  </style>
</head>
<body>
  <div class="card">
    <div class="card-header">
      <h1>ESP32 Control Panel</h1>
      <p>Configure WiFi and control devices</p>
    </div>

    <div class="card-body">
      <div class="status-bar %STATUS_CLASS%">%STATUS_MSG%</div>

      <div class="section-label">WiFi Configuration</div>
      <form action="/save" method="POST">
        <div class="input-group">
          <input type="text" name="ssid" placeholder="Network Name (SSID)" required>
        </div>
        <div class="input-group">
          <input type="password" name="password" placeholder="Password">
        </div>
        <button type="submit" class="btn btn-primary">Save and Connect</button>
      </form>

      <div class="divider"><span>Device Control</span></div>

      <div class="device-row %DEVICE_CLASS%" id="deviceRow">
        <div class="device-left">
          <div class="bulb-icon">
            <svg viewBox="0 0 24 24" xmlns="http://www.w3.org/2000/svg">
              <path d="M9 21c0 .55.45 1 1 1h4c.55 0 1-.45 1-1v-1H9v1zm3-19C8.14 2 5 5.14 5 9c0 2.38 1.19 4.47 3 5.74V17c0 .55.45 1 1 1h6c.55 0 1-.45 1-1v-2.26c1.81-1.27 3-3.36 3-5.74 0-3.86-3.14-7-7-7z"/>
            </svg>
          </div>
          <div>
            <div class="device-label">Relay</div>
            <div class="device-sub" id="deviceStatus">%DEVICE_STATUS%</div>
          </div>
        </div>
        <label class="switch">
          <input type="checkbox" id="bulbToggle" %CHECKED% onchange="toggleBulb(this.checked)">
          <span class="slider"></span>
        </label>
      </div>
    </div>
  </div>

  <script>
    function toggleBulb(state) {
      fetch('/bulb?state=' + (state ? 'on' : 'off'))
        .then(function(r) { return r.json(); })
        .then(function(data) {
          var row = document.getElementById('deviceRow');
          var label = document.getElementById('deviceStatus');
          if (data.state === 'on') {
            row.classList.add('on');
            label.textContent = 'Turned On';
          } else {
            row.classList.remove('on');
            label.textContent = 'Turned Off';
          }
        })
        .catch(function() {
          alert('Failed to reach device.');
        });
    }
  </script>
</body>
</html>
)rawliteral";

// ==================== HELPER: Generate HTML with dynamic values ====================
String getLoginPage() {
  String page = FPSTR(loginPage);
  bool connected = (WiFi.status() == WL_CONNECTED);

  if (connected) {
    page.replace("%STATUS_CLASS%", "ok");
    page.replace("%STATUS_MSG%", "Connected: " + ssid + " &middot; IP " + WiFi.localIP().toString());
  } else {
    page.replace("%STATUS_CLASS%", "fail");
    page.replace("%STATUS_MSG%", "Not connected to any WiFi network");
  }

  if (bulbState) {
    page.replace("%DEVICE_CLASS%", "on");
    page.replace("%DEVICE_STATUS%", "Turned On");
    page.replace("%CHECKED%", "checked");
  } else {
    page.replace("%DEVICE_CLASS%", "");
    page.replace("%DEVICE_STATUS%", "Turned Off");
    page.replace("%CHECKED%", "");
  }

  return page;
}

// ==================== SERVER HANDLERS ====================
void handleRoot() {
  server.send(200, "text/html", getLoginPage());
}

void handleSave() {
  ssid = server.arg("ssid");
  password = server.arg("password");

  preferences.begin("wifi-config", false);
  preferences.putString("ssid", ssid);
  preferences.putString("password", password);
  preferences.end();

  String msg = "<html><body style='font-family:sans-serif;background:#0f172a;color:#e2e8f0;"
               "display:flex;align-items:center;justify-content:center;height:100vh;margin:0;'>"
               "<div style='text-align:center;'>"
               "<div style='width:56px;height:56px;border-radius:50%;background:rgba(34,197,94,0.15);"
               "display:inline-flex;align-items:center;justify-content:center;margin-bottom:16px;'>"
               "<svg width='28' height='28' fill='#4ade80' viewBox='0 0 24 24'><path d='M9 16.17L4.83 12l-1.42 1.41L9 19 21 7l-1.41-1.41z'/></svg>"
               "</div>"
               "<h2 style='font-size:20px;margin-bottom:8px;'>Credentials Saved</h2>"
               "<p style='color:#64748b;font-size:14px;'>Attempting to connect to <b style='color:#e2e8f0;'>" + ssid + "</b></p>"
               "<a href='/' style='display:inline-block;margin-top:24px;padding:10px 28px;"
               "background:#3b82f6;color:#fff;border-radius:8px;text-decoration:none;font-size:14px;"
               "font-weight:600;'>Back to Panel</a>"
               "</div></body></html>";
  server.send(200, "text/html", msg);

  wifiCredentials = true;
  lastCheckTime = 0;
  currentState = STATE_IDLE;
}

void handleBulb() {
  String stateParam = server.arg("state");
  if (stateParam == "on") {
    bulbState = true;
  } else if (stateParam == "off") {
    bulbState = false;
  }

  String json = "{\"state\":\"" + String(bulbState ? "on" : "off") + "\"}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

void handleCaptivePortal() {
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

// ==================== SETUP ====================
void setup() {
  Serial.begin(115200);
  delay(1000);

  preferences.begin("wifi-config", true);
  ssid = preferences.getString("ssid", "");
  password = preferences.getString("password", "");
  preferences.end();

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("ESP32-Config-AP", "12345678");

  dnsServer.start(DNS_PORT, "*", IPAddress(192, 168, 4, 1));

  Serial.println("\n===== System Started =====");
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  if (ssid.length() > 0) {
    wifiCredentials = true;
    Serial.println("Saved credentials found for: " + ssid);
  }

  server.on("/", handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/bulb", handleBulb);
  server.onNotFound(handleCaptivePortal);

  server.begin();
  Serial.println("Web server started");
  Serial.println("=========================\n");
}

// ==================== MAIN LOOP ====================
void loop() {
  dnsServer.processNextRequest();
  server.handleClient();

  unsigned long currentMillis = millis();

  switch (currentState) {

    case STATE_IDLE:
      if (wifiCredentials &&
          (lastCheckTime == 0 || (currentMillis - lastCheckTime) >= CHECK_INTERVAL)) {
        lastCheckTime = currentMillis;
        stateStartTime = currentMillis;
        currentState = STATE_SCANNING;
        WiFi.scanNetworks(true);
        Serial.println("[SCAN] Started async WiFi scan");
      }
      break;

    case STATE_SCANNING: {
      int scanResult = WiFi.scanComplete();

      if (scanResult >= 0) {
        bool ssidFound = false;
        int32_t rssi = 0;

        for (int i = 0; i < scanResult; i++) {
          if (WiFi.SSID(i) == ssid) {
            ssidFound = true;
            rssi = WiFi.RSSI(i);
            break;
          }
        }
        WiFi.scanDelete();

        if (ssidFound) {
          Serial.printf("[SCAN] Found '%s' (RSSI: %d dBm)\n", ssid.c_str(), rssi);
          Serial.println("[CONN] Attempting connection...");
          WiFi.begin(ssid.c_str(), password.c_str());
          stateStartTime = currentMillis;
          currentState = STATE_CONNECTING;
        } else {
          Serial.println("[SCAN] Target SSID not found in scan results");
          currentState = STATE_IDLE;
        }
      }
      else if (scanResult == WIFI_SCAN_FAILED) {
        WiFi.scanDelete();
        Serial.println("[SCAN] Scan failed");
        currentState = STATE_IDLE;
      }
      else if ((currentMillis - stateStartTime) > SCAN_TIMEOUT) {
        WiFi.scanDelete();
        Serial.println("[SCAN] Scan timed out");
        currentState = STATE_IDLE;
      }
      break;
    }

    case STATE_CONNECTING:
      if (WiFi.status() == WL_CONNECTED) {
        Serial.println("[CONN] Success!");
        Serial.print("[CONN] STA IP: ");
        Serial.println(WiFi.localIP());
        currentState = STATE_CONNECTED;
      }
      else if ((currentMillis - stateStartTime) > CONNECT_TIMEOUT) {
        Serial.println("[CONN] Failed - wrong password or AP unreachable");
        WiFi.disconnect(true, true);
        currentState = STATE_IDLE;
      }
      break;

    case STATE_CONNECTED:
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[CONN] Connection lost");
        WiFi.disconnect(true);
        lastCheckTime = 0;
        currentState = STATE_IDLE;
      }
      break;
  }
}


/*
=============================================================================
  EXPLANATION OF LESS COMMON / TRICKY PARTS
=============================================================================

1) PROGMEM + FPSTR()
----------------------
The HTML string is stored in flash memory (PROGMEM) instead of RAM.
ESP32 has plenty of flash but limited RAM. A large HTML string in RAM
would waste memory. FPSTR() converts the PROGMEM pointer back to a
regular String object temporarily so we can call .replace() on it.
The result of .replace() is a normal RAM String, which is fine because
we only hold it briefly while sending the HTTP response.

2) WiFi.scanNetworks(true)  -- the "true" parameter
----------------------------------------------------
Passing "true" makes the scan ASYNCHRONOUS (non-blocking).
Without it, scanNetworks() blocks for 2-5 seconds, during which
the web server becomes unresponsive and DNS captive portal stops
working. With async scan, loop() keeps running, and we poll the
result using WiFi.scanComplete() in the STATE_SCANNING case.

  Return values of WiFi.scanComplete():
    -2  = WIFI_SCAN_FAILED  (scan didn't start or failed)
    -1  = scan still running (keep waiting)
   >=0  = number of networks found (scan is done)

3) WiFi.scanDelete()
--------------------
After reading scan results, you MUST call scanDelete() to free the
internal buffer. If you forget, the next scan will fail or return
stale data. This is a common source of bugs.

4) WiFi.disconnect(true, true)
-------------------------------
First "true"  = turn off the WiFi radio (save power).
Second "true" = clear the stored SSID/password from the ESP32's
                internal WiFi library cache.
Without the second flag, ESP32 may auto-reconnect to a wrong AP.

5) WiFi.mode(WIFI_AP_STA)
--------------------------
Runs both Access Point AND Station simultaneously.
- AP mode: creates "ESP32-Config-AP" so the user can always connect.
- STA mode: connects to the user's home WiFi as a client.
This dual mode is what lets the captive portal work while also
maintaining an internet connection.

6) DNSServer with wildcard "*"
-------------------------------
dnsServer.start(DNS_PORT, "*", IPAddress(192,168,4,1));

The "*" means: intercept ALL DNS queries and reply with 192.168.4.1
regardless of what domain the phone/browser is asking for.
This is how captive portals work -- when a phone connects to the AP
and tries to load "captive.apple.com" or any random URL, the DNS
server tells it "that domain is at 192.168.4.1" which is our ESP32.
The browser then loads our page instead.

The catch-all handler handleCaptivePortal() sends a 302 redirect
to "http://192.168.4.1/" for any URL that doesn't match /, /save,
or /bulb. Combined with the DNS trick, this ensures the user
always lands on our page.

7) server.onNotFound(handleCaptivePortal)
------------------------------------------
Any request that doesn't match a registered route (/, /save, /bulb)
gets redirected to the root page. This is essential for captive
portals because phones/browsers try many different URLs when
detecting a captive portal (e.g., generate_204, hotdetect, etc.).

8) R"rawliteral(...)rawliteral"
-------------------------------
This is a C++11 "raw string literal". Everything between ( and )
is treated as plain text -- no need to escape quotes, backslashes,
or special characters. The "rawliteral" is just an arbitrary
delimiter name; it can be any word. This makes embedding HTML/CSS/JS
inside C++ code much cleaner.

9) Why stateStartTime is reset in each state transition
--------------------------------------------------------
Each state (SCANNING, CONNECTING) has its own timeout. By recording
when we ENTERED that state, we can calculate how long we've been
waiting and bail out if it takes too long. Without this, a failed
scan or connection could hang the state machine forever.

10) The bulb toggle uses fetch() with JSON response
----------------------------------------------------
Instead of a full page reload, the JavaScript sends a lightweight
GET request to /bulb?state=on (or off). The ESP32 replies with a
tiny JSON payload {"state":"on"} and the JavaScript updates only
the relevant UI elements. This is much faster and smoother than
reloading the entire HTML page for a single toggle.

=============================================================================
*/