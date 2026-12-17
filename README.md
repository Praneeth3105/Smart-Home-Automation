# HomeLight — Complete NodeMCU Smart Home Automation Project

The project controls four traffic light LED modules using a NodeMCU ESP8266, a four-channel relay, Firebase Realtime Database, and a browser-based web dashboard. No MIT App Inventor or separate Python backend is required.

## Project structure
```text
HomeLight_Complete_Project/
├── firmware/
│   ├── HomeLight_NodeMCU/
│   │   ├── HomeLight_NodeMCU.ino
│   │   ├── secrets.h
│   │   ├── secrets.example.h
│   │   └── roots.h
│   └── Relay_Test/
│       └── Relay_Test.ino
├── web/
│   └── index.html
├── firebase/
│   ├── firebase-data.json
│   └── firebase-rules.json
├── CONNECTIONS.md
├── README.md
└── .gitignore
```

## Step 1 — Wire and test the hardware

Read CONNECTIONS.md. Upload firmware/Relay_Test/Relay_Test.ino and verify each module individually before connecting to Firebase. Use low-voltage loads only. The firmware assumes 3.3 V-compatible relay inputs and active-LOW logic.

## Step 2 — Configure Firebase

Use the existing project. Do not create a new project if the existing one is already configured.

1. Firebase Console → Authentication → Sign-in method → enable Email/Password.
2. Authentication → Users: add a user if necessary and copy that user's UID. Use a project-specific email and password.
3. Realtime Database → Data: confirm /smart_home has room1, room2, room3, room4 as Boolean false/true (not text strings). The firebase-data.json file shows the expected schema. If your database is empty, import the file at root while the device is disconnected. **Do not import at the root of a populated database:** it can overwrite unrelated data and issue OFF commands. Create only the missing keys manually instead.
4. Realtime Database → Rules: for a dedicated empty project use firebase-rules.json, replacing YOUR_USER_UID with the actual UID. For an existing project, merge just the smart_home rule into the existing rules. Publish. Keep read/write access restricted; do not use public rules.
5. Project settings → General: copy the Web API Key.
6. Realtime Database → Data: copy the full database root URL, including its regional hostname if present. Do not append /smart_home or .json.

Both the firmware and web dashboard can use the same permitted project user. For this prototype, the NodeMCU holds that user's credential locally. For a production system, provision distinct limited device credentials and appropriate rules.

## Step 3 — Configure Arduino IDE

1. Arduino IDE → File → Preferences → Additional boards manager URLs:
   ```text
   https://arduino.esp8266.com/stable/package_esp8266com_index.json
   ```
2. Tools → Board → Boards Manager: install esp8266 by ESP8266 Community (Arduino core 3.x).
3. Library Manager: install ArduinoJson by Benoit Blanchon, version 7.x.
4. Open firmware/HomeLight_NodeMCU/HomeLight_NodeMCU.ino in Arduino IDE. Keep all .h files beside the sketch.
5. Select Tools → Board → NodeMCU 1.0 (ESP-12E Module), Upload Speed 115200 and your current COM port. Do not select ESP32 Dev Module.

## Step 4 — Enter credentials and upload

Open the secrets.h tab and replace the placeholders for:
- WIFI_SSID
- WIFI_PASSWORD
- FIREBASE_API_KEY
- FIREBASE_DATABASE_URL
- FIREBASE_EMAIL
- FIREBASE_PASSWORD

If your Wi-Fi is open, set WIFI_PASSWORD to an empty string; use a trusted secured network instead if possible.

The board must use 2.4 GHz Wi-Fi with internet access and working DNS/NTP. If the NodeMCU cannot validate the HTTPS server, the firmware refuses the connection rather than accepting an unverified server. roots.h bundles trusted CA roots; update the bundle if legitimate Firebase certificate chains change. Never replace this with setInsecure for a real deployment.

Upload the sketch and open Serial Monitor at 115200 baud. Expected messages (illustrative):

```text
========== HOMELIGHT ESP8266 ==========
Relays initialized OFF. D1 D2 D5 D6.
Connecting to Wi-Fi...
Wi-Fi connected. IP: 192.168.1.105
Synchronizing clock for HTTPS...
Firebase authentication successful.
Firebase | R1:OFF R2:OFF R3:OFF R4:OFF
Room 1: ON
Firebase | R1:ON R2:OFF R3:OFF R4:OFF
```

If authentication succeeds but the database returns 401/403, check the exact UID and security rules. If NTP never completes, check the network's internet and time-service access. If relays cause resets, disconnect the load and verify voltage, supply current and relay compatibility.

## Step 5 — Run the web dashboard on Windows

In VS Code, open the HomeLight_Complete_Project folder. Open its terminal, then run:

```powershell
cd web
python -m http.server 8000 --bind 127.0.0.1
```

Open http://127.0.0.1:8000.

**Serve only the web directory**, not the full project folder; otherwise your firmware credentials could be exposed. No Python packages, Node.js, or extra installation (other than Python itself) are required. If this command does not work, check python --version or use py -m http.server 8000 --bind 127.0.0.1.

Click Connect Firebase, supply the same project database URL and API key, and sign in as the permitted Firebase user. Demo mode does not control any hardware.

## Step 6 — Live tests

1. While hardware is disconnected or in a safe low-voltage test state, confirm all four Firebase keys are false.
2. Upload firmware, connect hardware safely, and verify logs.
3. In the Firebase console, toggle room1 to true, then false. Verify only room 1 responds.
4. Test each dashboard switch independently.
5. After confirming safe power capacity, test All ON (four modules, twelve LEDs), then All OFF.
6. Disconnect NodeMCU Wi-Fi and check that the relays switch OFF when the device detects the disconnection or when a failed cloud read returns.
7. Reconnect. The firmware applies the latest stored cloud commands again, which may turn a room back ON. This is intentional for this demonstration.

The web app shows requested Firebase commands only, not confirmed physical relay feedback. Device polling is paced at about 1.5 seconds plus HTTPS request time; browser reads approximately every 2 seconds. Actual switching latency depends on the network. A failed/invalid device read turns all relays off after the request returns, not within a guaranteed hard real-time deadline. Browser disconnection by itself does not write OFF to Firebase.

## Secret handling

- Do not upload real secrets.h contents to GitHub. The supplied .gitignore excludes that file; share secrets.example.h instead.
- Firmware credentials on the flash may be recoverable by someone with physical access.
- The web dashboard keeps tokens and credentials in memory, and requires sign-in again after a refresh.
- Use HTTPS hosting for remote deployments. Do not expose the Python test server publicly.

## Verification and limitations

The included dashboard logic was tested with mocked Firebase API responses. The new firmware was checked for consistency with the database schema, GPIO mapping, credential placeholders, and certificate bundle. Arduino hardware toolchain and physical hardware were not available to compile or upload this sketch here. Verify compilation in Arduino IDE and use the relay test first. Exact relay voltage, regulator capacity and LED module resistor values must be checked on your actual hardware.

## Technical references

- Firebase authentication REST: https://firebase.google.com/docs/reference/rest/auth/
- Firebase authenticated RTDB REST: https://firebase.google.com/docs/database/rest/auth
- Firebase writes: https://firebase.google.com/docs/database/rest/save-data
- ESP8266 BearSSL validation: https://arduino-esp8266.readthedocs.io/en/latest/esp8266wifi/bearssl-client-secure-class.html
- Google Trust Services CA hierarchy: https://developers.google.com/public-key-infrastructure/faq/ca-hierarchy
