#include <Arduino.h>
#include <ThreeWire.h>
#include <RtcDS1302.h>
#include "BluetoothSerial.h"

// --- RTC PIN CONNECTIONS ---
#define RTC_RST 5
#define RTC_DAT 19
#define RTC_CLK 18

// --- OTHER COMPONENTS ---
#define BUZZER_PIN 25
#define LOCK_PIN 26

// --- RTC INSTANCE ---
ThreeWire myWire(RTC_DAT, RTC_CLK, RTC_RST);
RtcDS1302<ThreeWire> rtc(myWire);

BluetoothSerial SerialBT;

// --- GLOBAL VARIABLES ---
bool lockState = false;
bool btConnected = false;

void beep(int durationMs) {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(durationMs);
  digitalWrite(BUZZER_PIN, LOW);
}

void beepPattern(int count, int onTime, int offTime) {
  for (int i = 0; i < count; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(onTime);
    digitalWrite(BUZZER_PIN, LOW);
    if (i < count - 1) delay(offTime);
  }
}

String formatNow() {
  RtcDateTime now = rtc.GetDateTime();
  char buf[64];
  snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u",
           now.Year(), now.Month(), now.Day(), now.Hour(), now.Minute(), now.Second());
  return String(buf);
}

void logEvent(const char *eventName) {
  String ts = formatNow();
  String msg = "[" + ts + "] " + String(eventName);
  Serial.println(msg);
  if (btConnected) {
    SerialBT.println(msg);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println();
  Serial.println("====================================");
  Serial.println("   SMART LOCK SYSTEM STARTING");
  Serial.println("====================================");

  // Initialize components
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LOCK_PIN, OUTPUT);
  digitalWrite(LOCK_PIN, LOW);
  Serial.println("Components initialized");

  // Initialize RTC
  rtc.Begin();
    // ADD THIS SINGLE LINE - Set RTC to computer's compile time
    rtc.SetDateTime(RtcDateTime(__DATE__, __TIME__));


  if (!rtc.IsDateTimeValid()) {
    Serial.println("RTC: Setting to compile time");
    RtcDateTime compiled = RtcDateTime(__DATE__, __TIME__);
    rtc.SetDateTime(compiled);
  }
  Serial.println("RTC initialized");

  // Initialize Bluetooth
  if (!SerialBT.begin("SmartLock")) {
    Serial.println("❌ BLUETOOTH FAILED TO START!");
    while (1) {
      beep(100);
      delay(1000);
    }
  }
  
  SerialBT.setTimeout(100);
  
  Serial.println("✅ BLUETOOTH STARTED SUCCESSFULLY!");
  Serial.println("📱 Device Name: SmartLock");
  Serial.println("📶 Waiting for connections...");
  Serial.print("🕐 System Time: ");
  Serial.println(formatNow());
  Serial.println("====================================");
  
  // Startup beep sequence
  beepPattern(2, 100, 50);
}

void setLockState(bool locked) {
  if (lockState == locked) return;
  
  lockState = locked;
  digitalWrite(LOCK_PIN, locked ? HIGH : LOW);
  
  if (locked) {
    beepPattern(1, 200, 0);
    logEvent("SYSTEM LOCKED");
    if (SerialBT.hasClient()) SerialBT.println("OK_LOCKED");
  } else {
    beepPattern(2, 100, 50);
    logEvent("SYSTEM UNLOCKED");
    if (SerialBT.hasClient()) SerialBT.println("OK_UNLOCKED");
  }
}

void sendStatus() {
  String st = lockState ? "LOCKED" : "UNLOCKED";
  String out = "STATUS:" + st + ",TIME:" + formatNow();
  Serial.println("Sending status: " + out);
  if (SerialBT.hasClient()) SerialBT.println(out);
}

void handleCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();
  
  Serial.print("Processing command: ");
  Serial.println(cmd);
  
  if (cmd == "LOCK") {
    setLockState(true);
  } else if (cmd == "UNLOCK") {
    setLockState(false);
  } else if (cmd == "STATUS") {
    sendStatus();
  } else {
    Serial.print("Unknown command: ");
    Serial.println(cmd);
    if (SerialBT.hasClient()) SerialBT.println("ERR_UNKNOWN_CMD");
  }
}

void loop() {
  // Check if Bluetooth client is connected
  if (SerialBT.hasClient() && !btConnected) {
    btConnected = true;
    Serial.println("📱 Bluetooth Client Connected!");
    beepPattern(3, 50, 50);
    logEvent("BLUETOOTH CONNECTED");
  } else if (!SerialBT.hasClient() && btConnected) {
    btConnected = false;
    Serial.println("📱 Bluetooth Client Disconnected!");
    beepPattern(1, 200, 0);
    logEvent("BLUETOOTH DISCONNECTED");
  }

  // Handle incoming Bluetooth commands
  if (SerialBT.available()) {
    String cmd = SerialBT.readString();
    cmd.trim();
    if (cmd.length() > 0) {
      Serial.print("Received: ");
      Serial.println(cmd);
      handleCommand(cmd);
    }
  }

  // Handle USB Serial input for debugging
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd.length() > 0) {
      handleCommand(cmd);
    }
  }

  delay(50);
}