#include <WiFi.h>
#include <Wire.h>
#include <RTClib.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include "secrets.h"

const bool SET_RTC_TIME_ONCE = false; // Change to true ONLY for first upload

const int PIN_REED_MORNING   = 18;
const int PIN_REED_AFTERNOON = 19;
const int PIN_REED_NIGHT     = 32;
const int PIN_LED_MORNING    = 25;
const int PIN_LED_AFTERNOON  = 26;
const int PIN_LED_NIGHT      = 27;
const int PIN_BUZZER         = 23;

String timeMorning   = "08:00";
String timeAfternoon = "14:00";
String timeNight     = "21:00";

const unsigned long WAIT_MS = 60UL * 1000UL; // 1 Minute

RTC_DS3231 rtc;
String idToken = "";

struct Chamber {
  const char* key;
  int reedPin;
  int ledPin;
  String timeStr;
  bool triggered, waiting, opened;
  unsigned long waitStart;
  int lastReedState;
  int dayFired;
};

Chamber chambers[3];

void setup() {
  Serial.begin(115200);
  
  pinMode(PIN_REED_MORNING, INPUT_PULLUP);
  pinMode(PIN_REED_AFTERNOON, INPUT_PULLUP);
  pinMode(PIN_REED_NIGHT, INPUT_PULLUP);
  pinMode(PIN_LED_MORNING, OUTPUT);
  pinMode(PIN_LED_AFTERNOON, OUTPUT);
  pinMode(PIN_LED_NIGHT, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  chambers[0] = {"morning", PIN_REED_MORNING, PIN_LED_MORNING, timeMorning, false, false, false, 0, HIGH, -1};
  chambers[1] = {"afternoon", PIN_REED_AFTERNOON, PIN_LED_AFTERNOON, timeAfternoon, false, false, false, 0, HIGH, -1};
  chambers[2] = {"night", PIN_REED_NIGHT, PIN_LED_NIGHT, timeNight, false, false, false, 0, HIGH, -1};

  Wire.begin(21, 22);
  if (!rtc.begin()) Serial.println("Clock not found");
  else if (SET_RTC_TIME_ONCE) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nWiFi connected!");

  loginToFirebase();
  fetchSettings();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) return;

  DateTime now = rtc.now();
  int dayOfYear = now.dayOfTheYear();

  for (int i = 0; i < 3; i++) {
    if (chambers[i].dayFired != dayOfYear) {
      chambers[i].triggered = false; chambers[i].waiting = false; chambers[i].opened = false; chambers[i].dayFired = -1;
    }
  }

  for (int i = 0; i < 3; i++) handleChamber(i, now);
  handleHardware();
  checkReeds(now);
  delay(200);
}

void handleChamber(int i, DateTime now) {
  Chamber &c = chambers[i];
  String nowHM = twoDigits(now.hour()) + ":" + twoDigits(now.minute());

  if (!c.triggered && nowHM == c.timeStr) {
    c.triggered = true; c.waiting = true; c.opened = false; c.waitStart = millis(); c.dayFired = now.dayOfTheYear();
    logEvent(c.key, "WAITING"); uploadStatus();
  }

  if (c.waiting && !c.opened && millis() - c.waitStart > WAIT_MS) {
    c.waiting = false;
    logEvent(c.key, "MISSED"); pushAlert(c.key); uploadStatus();
  }
}

void checkReeds(DateTime now) {
  for (int i = 0; i < 3; i++) {
    Chamber &c = chambers[i];
    int state = digitalRead(c.reedPin);
    if (state != c.lastReedState) {
      c.lastReedState = state;
      if (state == HIGH && c.waiting) { // Cover opened
        c.opened = true; c.waiting = false; digitalWrite(c.ledPin, LOW);
        logEvent(c.key, "OPENED"); logEvent(c.key, "TAKEN"); uploadStatus();
      }
    }
  }
}

void handleHardware() {
  bool anyWaiting = false;
  for (int i = 0; i < 3; i++) {
    if (chambers[i].waiting) { anyWaiting = true; digitalWrite(chambers[i].ledPin, HIGH); }
    else digitalWrite(chambers[i].ledPin, LOW);
  }
  if (anyWaiting) { tone(PIN_BUZZER, 1000); } else { noTone(PIN_BUZZER); }
}

// --- Firebase REST API ---
void loginToFirebase() {
  HTTPClient http;
  http.begin("https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=" + String(API_KEY));
  http.addHeader("Content-Type", "application/json");
  String payload = "{\"email\":\"" + String(BOX_EMAIL) + "\",\"password\":\"" + String(BOX_PASSWORD) + "\",\"returnSecureToken\":true}";
  int code = http.POST(payload);
  if (code == 200) {
    JsonDocument doc; deserializeJson(doc, http.getString());
    idToken = doc["idToken"].as<String>();
    Serial.println("Box logged in!");
  } else {
    Serial.println("Box login FAILED: " + String(code));
  }
  http.end();
}

void fetchSettings() {
  HTTPClient http;
  http.begin(String(FIREBASE_URL) + "/settings.json?auth=" + idToken);
  if (http.GET() == 200) {
    JsonDocument doc; deserializeJson(doc, http.getString());
    if(doc.containsKey("morningTime")) chambers[0].timeStr = doc["morningTime"].as<String>();
    if(doc.containsKey("afternoonTime")) chambers[1].timeStr = doc["afternoonTime"].as<String>();
    if(doc.containsKey("nightTime")) chambers[2].timeStr = doc["nightTime"].as<String>();
  }
  http.end();
}

void uploadStatus() {
  String json = "{";
  for (int i = 0; i < 3; i++) {
    if(i>0) json += ",";
    json += "\"" + String(chambers[i].key) + "\":{\"state\":\"" + (chambers[i].waiting ? "WAITING" : "RESTING") + "\",\"time\":\"" + timestampNow() + "\"}";
  }
  json += "}";
  httpPut(String(FIREBASE_URL) + "/status.json?auth=" + idToken, json);
  httpPatch(String(FIREBASE_URL) + "/device.json?auth=" + idToken, "{\"lastSeen\":\"" + timestampNow() + "\"}");
}

void logEvent(const char* chamber, const char* event) {
  String json = "{\"chamber\":\"" + String(chamber) + "\",\"event\":\"" + String(event) + "\",\"time\":\"" + timestampNow() + "\"}";
  httpPost(String(FIREBASE_URL) + "/logs.json?auth=" + idToken, json);
}

void pushAlert(const char* chamber) {
  String json = "{\"chamber\":\"" + String(chamber) + "\",\"message\":\"Medicine NOT taken\",\"time\":\"" + timestampNow() + "\",\"acknowledged\":false}";
  httpPost(String(FIREBASE_URL) + "/alerts.json?auth=" + idToken, json);
}

String timestampNow() {
  DateTime now = rtc.now();
  return String(now.year()) + "-" + twoDigits(now.month()) + "-" + twoDigits(now.day()) + " " + twoDigits(now.hour()) + ":" + twoDigits(now.minute()) + ":" + twoDigits(now.second());
}
String twoDigits(int n) { return (n < 10 ? "0" : "") + String(n); }

void httpPut(String url, String body) { HTTPClient h; h.begin(url); h.addHeader("Content-Type", "application/json"); h.PUT(body); h.end(); }
void httpPatch(String url, String body) { HTTPClient h; h.begin(url); h.addHeader("Content-Type", "application/json"); h.PATCH(body); h.end(); }
void httpPost(String url, String body) { HTTPClient h; h.begin(url); h.addHeader("Content-Type", "application/json"); h.POST(body); h.end(); }