/*
  HomeLight: NodeMCU 1.0 (ESP-12E / ESP8266)
  Four-relay, low-voltage LED demonstration.
  Firebase RTDB: /smart_home/room1 ... /smart_home/room4 (Boolean).
  ArduinoJson 7.x; ESP8266 Arduino core 3.x.
  Configure secrets.h before uploading.
*/
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <ArduinoJson.h>
#include <time.h>
#include "secrets.h"
#include "roots.h"

// NodeMCU printed labels: D1, D2, D5, D6.
constexpr uint8_t RELAY_PINS[4] = {5, 4, 14, 12};
constexpr uint8_t RELAY_ON = LOW;   // Active-LOW relay module
constexpr uint8_t RELAY_OFF = HIGH; // Swap these two constants for active-HIGH
const char* const ROOM_KEYS[4] = {"room1", "room2", "room3", "room4"};

constexpr uint32_t POLL_MS = 1500;
constexpr uint32_t WIFI_RETRY_MS = 15000;
constexpr uint32_t AUTH_RETRY_MS = 10000;
constexpr uint32_t HTTP_TIMEOUT_MS = 5000;

bool roomState[4] = {false, false, false, false};
bool wifiWasConnected = false;
bool ntpStarted = false;
bool configured = false;
bool triedAuth = false;
uint32_t lastWifiAttempt = 0;
uint32_t lastAuthAttempt = 0;
uint32_t lastAuthSuccess = 0;
uint32_t renewAfterMs = 3000000;
uint32_t lastPoll = 0;
uint32_t lastStatus = 0;
String idToken;
String dbUrl;

BearSSL::X509List* trustAnchors = nullptr;

bool elapsed(uint32_t now, uint32_t previous, uint32_t interval) {
  return static_cast<uint32_t>(now - previous) >= interval;
}

void setRoom(uint8_t room, bool on) {
  digitalWrite(RELAY_PINS[room], on ? RELAY_ON : RELAY_OFF);
  if (roomState[room] != on) {
    roomState[room] = on;
    Serial.printf("Room %u: %s\n", static_cast<unsigned>(room + 1), on ? "ON" : "OFF");
  }
}

void allOff() {
  for (uint8_t i = 0; i < 4; ++i) setRoom(i, false);
}

void initRelays() {
  for (uint8_t i = 0; i < 4; ++i) {
    // Set output latch inactive before enabling output.
    digitalWrite(RELAY_PINS[i], RELAY_OFF);
    pinMode(RELAY_PINS[i], OUTPUT);
  }
  allOff();
}

bool validConfig() {
  if (String(WIFI_SSID) == "YOUR_WIFI_NAME" ||
      String(FIREBASE_API_KEY) == "YOUR_WEB_API_KEY" ||
      String(FIREBASE_EMAIL) == "YOUR_FIREBASE_EMAIL" ||
      String(FIREBASE_PASSWORD) == "YOUR_FIREBASE_PASSWORD") return false;
  dbUrl = FIREBASE_DATABASE_URL;
  dbUrl.trim();
  while (dbUrl.endsWith("/")) dbUrl.remove(dbUrl.length() - 1);
  if (!dbUrl.startsWith("https://") || dbUrl.indexOf("YOUR_PROJECT") >= 0) return false;
  String host = dbUrl.substring(8);
  if (host.length() == 0 || host.indexOf('/') >= 0 || host.indexOf('?') >= 0 ||
      host.indexOf('#') >= 0 || host.indexOf('@') >= 0 || host.indexOf(':') >= 0) return false;
  return host.endsWith(".firebaseio.com") || host.endsWith(".firebasedatabase.app");
}

bool ensureNetwork() {
  const uint32_t now = millis();
  if (WiFi.status() != WL_CONNECTED) {
    allOff();
    if (wifiWasConnected) {
      Serial.println("Wi-Fi lost. All relays OFF.");
      wifiWasConnected = false;
      idToken = "";
      triedAuth = false;
    }
    if (elapsed(now, lastWifiAttempt, WIFI_RETRY_MS)) {
      lastWifiAttempt = now;
      Serial.println("Retrying Wi-Fi...");
      WiFi.reconnect();
    }
    return false;
  }
  if (!wifiWasConnected) {
    wifiWasConnected = true;
    Serial.print("Wi-Fi connected. IP: ");
    Serial.println(WiFi.localIP());
  }
  if (!ntpStarted) {
    configTime(0, 0, "time.google.com", "pool.ntp.org");
    ntpStarted = true;
    Serial.println("Synchronizing clock for HTTPS...");
  }
  // Certificate validation needs a real UTC clock.
  if (time(nullptr) < 1700000000) {
    allOff();
    if (elapsed(now, lastStatus, 5000)) {
      lastStatus = now;
      Serial.println("Waiting for NTP. Check internet access.");
    }
    return false;
  }
  return true;
}

void reportHttpError(const char* stage, int code, BearSSL::WiFiClientSecure& client) {
  Serial.printf("%s HTTP status: %d\n", stage, code);
  if (code < 0) {
    char detail[120] = {0};
    int ssl = client.getLastSSLError(detail, sizeof(detail));
    if (ssl) Serial.printf("TLS error %d: %s\n", ssl, detail);
  }
}

// Authenticate again before the Firebase ID token expires.
// No passwords, API URLs containing tokens, or tokens are printed.
bool firebaseLogin() {
  BearSSL::WiFiClientSecure client;
  client.setTrustAnchors(trustAnchors);
  client.setSSLVersion(BR_TLS12, BR_TLS12);
  HTTPClient http;
  http.useHTTP10(true); // Unchunked response for ArduinoJson stream parsing.
  http.setTimeout(HTTP_TIMEOUT_MS);
  const String url = String("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=") + FIREBASE_API_KEY;
  if (!http.begin(client, url)) {
    Serial.println("Unable to initialize Firebase authentication.");
    return false;
  }
  http.addHeader("Content-Type", "application/json");
  JsonDocument req;
  req["email"] = FIREBASE_EMAIL;
  req["password"] = FIREBASE_PASSWORD;
  req["returnSecureToken"] = true;
  String body;
  serializeJson(req, body);
  int code = http.POST(body);

  bool ok = false;
  if (code == 200) {
    JsonDocument filter, response;
    filter["idToken"] = true;
    filter["expiresIn"] = true;
    DeserializationError err = deserializeJson(response, http.getStream(), DeserializationOption::Filter(filter));
    const char* token = response["idToken"] | "";
    if (!err && token[0] != '\0') {
      idToken = token;
      const char* lifetime = response["expiresIn"] | "3600";
      long seconds = atol(lifetime);
      if (seconds < 10 || seconds > 3600) seconds = 3600;
      // Renew early, normally 5 minutes before the 1-hour expiry.
      renewAfterMs = seconds > 600 ? (seconds - 300) * 1000UL : (seconds / 2) * 1000UL;
      lastAuthSuccess = millis();
      Serial.println("Firebase authentication successful.");
      ok = true;
    } else {
      Serial.println("Firebase authentication returned invalid JSON/token.");
    }
  } else {
    reportHttpError("Firebase login", code, client);
    if (code == 400 || code == 403) Serial.println("Check API key, email/password and Email/Password sign-in.");
  }
  http.end();
  return ok;
}

// Read all four room commands in a single GET. Reject non-Boolean or
// incomplete data so a malformed database cannot accidentally switch LEDs on.
bool readCommands() {
  BearSSL::WiFiClientSecure client;
  client.setTrustAnchors(trustAnchors);
  client.setSSLVersion(BR_TLS12, BR_TLS12);
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(HTTP_TIMEOUT_MS);

  const String url = dbUrl + "/smart_home.json?auth=" + idToken;
  if (!http.begin(client, url)) {
    Serial.println("Unable to initialize database read.");
    return false;
  }
  int code = http.GET();
  bool ok = false;
  if (code == 200) {
    JsonDocument response;
    DeserializationError err = deserializeJson(response, http.getStream());
    bool valid = !err && response.is<JsonObject>();
    bool next[4] = {false, false, false, false};
    if (valid) {
      for (uint8_t i = 0; i < 4; ++i) {
        if (!response[ROOM_KEYS[i]].is<bool>()) {
          valid = false;
          break;
        }
        next[i] = response[ROOM_KEYS[i]].as<bool>();
      }
    }
    if (valid) {
      for (uint8_t i = 0; i < 4; ++i) setRoom(i, next[i]);
      Serial.print("Firebase | ");
      for (uint8_t i = 0; i < 4; ++i) {
        Serial.printf("R%u:%s ", static_cast<unsigned>(i + 1), roomState[i] ? "ON" : "OFF");
      }
      Serial.println();
      ok = true;
    } else {
      Serial.println("Invalid data: /smart_home must have Boolean room1, room2, room3, room4.");
    }
  } else {
    reportHttpError("Firebase read", code, client);
    if (code == 401 || code == 403) {
      idToken = "";
      Serial.println("Check Firebase rules and the authenticated user's UID.");
    }
  }
  http.end();
  return ok;
}

void setup() {
  Serial.begin(115200);
  initRelays();
  Serial.println();
  Serial.println("========== HOMELIGHT ESP8266 ==========");
  Serial.println("Relays initialized OFF. D1 D2 D5 D6.");
  configured = validConfig();
  if (!configured) {
    Serial.println("Edit secrets.h with valid Firebase and Wi-Fi details, then upload again.");
    return;
  }

  // These roots are held for the lifetime of all TLS connections.
  trustAnchors = new BearSSL::X509List(TLS_ROOTS);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiAttempt = millis();
  Serial.println("Connecting to Wi-Fi...");
}

void loop() {
  if (!configured || !ensureNetwork()) {
    delay(50);
    return;
  }

  uint32_t now = millis();
  const bool renewalNeeded = idToken.length() == 0 || elapsed(now, lastAuthSuccess, renewAfterMs);
  if (renewalNeeded) {
    if (!triedAuth || elapsed(now, lastAuthAttempt, AUTH_RETRY_MS)) {
      triedAuth = true;
      lastAuthAttempt = now;
      if (!firebaseLogin()) {
        idToken = "";
        allOff();
        Serial.println("Authentication failed. Relays OFF. Retrying...");
      } else {
        // Read the current cloud state immediately after login.
        lastPoll = millis() - POLL_MS;
      }
    }
    if (idToken.length() == 0) {
      allOff();
      delay(50);
      return;
    }
  }

  now = millis();
  if (elapsed(now, lastPoll, POLL_MS)) {
    // Fail-safe: a failed/invalid read turns all relays off once the
    // network operation returns. It is not a hard real-time guarantee.
    if (!readCommands()) {
      allOff();
      Serial.println("Read failed. All relays OFF until a valid cloud command.");
    }
    lastPoll = millis();
  }
  delay(20);
}
