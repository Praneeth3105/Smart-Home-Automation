/* Low-voltage test for NodeMCU ESP8266 and a 4-channel relay.
   Serial Monitor: 115200 baud.
   Type 1, 2, 3, 4 to toggle that room; 0 = all OFF; a = all ON.
   Test individual modules first. Verify power/current before using all ON. */
constexpr uint8_t PINS[] = {5, 4, 14, 12};
constexpr uint8_t RELAY_ON = LOW;
constexpr uint8_t RELAY_OFF = HIGH;
bool on[4] = {false, false, false, false};
void setRoom(uint8_t i, bool state) {
  on[i] = state;
  digitalWrite(PINS[i], state ? RELAY_ON : RELAY_OFF);
  Serial.printf("Room %u: %s\n", static_cast<unsigned>(i + 1), state ? "ON" : "OFF");
}
void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(PINS[i], RELAY_OFF);
    pinMode(PINS[i], OUTPUT);
  }
  Serial.println("\nRelay test ready: 1-4 toggle, 0 all OFF, a all ON.");
}
void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c >= '1' && c <= '4') {
      uint8_t i = c - '1';
      setRoom(i, !on[i]);
    } else if (c == '0' || c == 'a' || c == 'A') {
      for (uint8_t i = 0; i < 4; i++) setRoom(i, c != '0');
    } else if (c != '\r' && c != '\n' && c != ' ') {
      Serial.println("Commands: 1 2 3 4 0 a");
    }
  }
  delay(5);
}
