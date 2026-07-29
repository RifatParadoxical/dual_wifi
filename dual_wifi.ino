#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

WebServer server(80);
Preferences preferences;

String ssid = "";
String password = "";
bool shouldConnect = false;

// HTML page for the configuration portal
const char loginPage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 WiFi Setup</title>
  <style>
    body { font-family: Arial; background: #f4f4f9; text-align: center; padding-top: 50px; }
    .card { background: white; max-width: 300px; margin: auto; padding: 20px; border-radius: 8px; box-shadow: 0 4px 8px rgba(0,0,0,0.1); }
    input { width: 90%; padding: 10px; margin: 10px 0; border: 1px solid #ccc; border-radius: 4px; }
    input[type="submit"] { background: #007BFF; color: white; border: none; font-weight: bold; cursor: pointer; }
    input[type="submit"]:hover { background: #0056b3; }
  </style>
</head>
<body>
  <div class="card">
    <h2>ESP32 Setup</h2>
    <form action="/save" method="POST">
      <input type="text" name="ssid" placeholder="WiFi SSID" required><br>
      <input type="password" name="password" placeholder="WiFi Password"><br>
      <input type="submit" value="Connect">
    </form>
  </div>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", loginPage);
}

void handleSave() {
  ssid = server.arg("ssid");
  password = server.arg("password");
  
  // Save credentials to ESP32 Flash memory
  preferences.begin("wifi-config", false);
  preferences.putString("ssid", ssid);
  preferences.putString("password", password);
  preferences.end();

  String mensaje = "<html><body><h2>Credentials saved! ESP32 is connecting to " + ssid + "...</h2></body></html>";
  server.send(200, "text/html", mensaje);
  
  delay(1000);
  shouldConnect = true;
}

void setup() {
  Serial.begin(115200);

  // Load saved credentials from Flash
  preferences.begin("wifi-config", true);
  ssid = preferences.getString("ssid", "");
  password = preferences.getString("password", "");
  preferences.end();

  // Try connecting if credentials exist
  if (ssid.length() > 0) {
    Serial.println("Attempting connection to saved WiFi...");
    WiFi.begin(ssid.c_str(), password.c_str());
    
    unsigned long startAttemptTime = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 7000) {
      delay(500);
      Serial.print(".");
    }
  }
  
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nStarting AP Mode...");
    WiFi.mode(WIFI_AP);
    WiFi.softAP("ESP32-Config-AP", "12345678");
    
    Serial.print("AP IP address: ");
    Serial.println(WiFi.softAPIP());

    server.on("/", handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.begin();
  } else {
    Serial.println("\nConnected successfully!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
  }
}

void loop() {
  if (WiFi.getMode() == WIFI_AP) {
    server.handleClient();
    
    if (shouldConnect) {
      delay(500);
      WiFi.mode(WIFI_STA);
      WiFi.begin(ssid.c_str(), password.c_str());
      
      unsigned long startAttemptTime = millis();
      while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 10000) {
        delay(500);
      }
      
      if (WiFi.status() == WL_CONNECTED) {
        Serial.println("Connected to STA successfully!");
        shouldConnect = false;
      } else {
        Serial.println("Failed to connect. Staying in AP mode...");
        WiFi.mode(WIFI_AP);
        WiFi.softAP("ESP32-Config-AP", "12345678");
        server.begin();
        
        // Ekhaneo false korlam, jate user abar form submit kore try korte pare
        // Webpage update na hole next time ar kokhonoi try korbena jeta logically ekta error
        // eta fix korar jonno aro update lagbe. apatoto emn e thakuk.      
        
        shouldConnect = false;
      }
    }
  } 
  else {
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi connection lost! Trying to reconnect...");
      
      unsigned long reconnectStart = millis();
      while (WiFi.status() != WL_CONNECTED && millis() - reconnectStart < 10000) {
        delay(1000);
      }
      
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println("\nReconnect failed. Switching back to AP Mode...");
        WiFi.mode(WIFI_AP);
        WiFi.softAP("ESP32-Config-AP", "12345678");
        server.begin();
      } else {
        Serial.println("\nReconnected successfully!");
      }
    }
  }
}
