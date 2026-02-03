#include <WiFi.h>
#include <WiFiUdp.h>
#include <NTPClient.h>
#include <ESP32Servo.h>
#include <WiFiManager.h>
#include <Preferences.h>

// =======================
// WiFiManager
// =======================
WiFiManager wm;
Preferences prefs;

// buffers for portal inputs
char tzValue[12]      = "7200";   // default UTC+2 = 7200 seconds
char nightModeStr[2]  = "0";
char halfHourStr[2]   = "1";
char nightStartStr[3] = "22";
char nightEndStr[3]   = "7";

// Parameters
WiFiManagerParameter nightModeParam(  "night",  "Night mode (1=on, 0=off)",         nightModeStr,  2);
WiFiManagerParameter halfHourParam(   "half",   "Half-hour rotate (1=on, 0=off)",    halfHourStr,   2);
WiFiManagerParameter nightStartParam( "nstart", "Night start hour (0-23)",           nightStartStr, 3);
WiFiManagerParameter nightEndParam(   "nend",   "Night end hour (0-23)",             nightEndStr,   3);

// Hidden timezone field
WiFiManagerParameter tzParam(
  "tz", "timezone", tzValue, 12,
  "placeholder=\"7200\" style=\"display:none;\""
);

// =======================
// Runtime config
// =======================
long timeZoneOffset   = 7200;
bool NIGHT_MODE       = false;
bool HALF_HOUR_ROTATE = true;
int  NIGHT_START_HOUR = 22;
int  NIGHT_END_HOUR   = 7;

// =======================
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", 0, 60000);

Servo myServo;
const int servoPin = 0; // XIAO ESP32-C6
const unsigned long TURN_TIME_MS = 900;

int lastHour = -1;
int lastHalfHour = -1;
unsigned long lastPrintTime = 0;
const unsigned long PRINT_INTERVAL = 10000;

// ---------------------------------------------------
// Timezone options
// ---------------------------------------------------
struct TzOption {
  const char* label;
  const char* value;
};

const TzOption TZ_OPTIONS[] = {
  {"UTC-12:00 Baker/Howland",               "-43200"},
  {"UTC-11:00 Samoa",                       "-39600"},
  {"UTC-10:00 Hawaii",                      "-36000"},
  {"UTC-09:00 Alaska",                      "-32400"},
  {"UTC-08:00 Pacific (US/Can)",            "-28800"},
  {"UTC-07:00 Mountain (US/Can)",           "-25200"},
  {"UTC-06:00 Central (US/Can)",            "-21600"},
  {"UTC-05:00 Eastern (US/Can)",            "-18000"},
  {"UTC-04:00 Atlantic (Canada)",           "-14400"},
  {"UTC-03:30 Newfoundland",                "-12600"},
  {"UTC-03:00 Brasilia / Buenos Aires",     "-10800"},
  {"UTC-02:00 Fernando de Noronha",          "-7200"},
  {"UTC-01:00 Azores / Cape Verde",          "-3600"},
  {"UTC±00:00 London / Lisbon / Dublin",         "0"},
  {"UTC+01:00 Berlin / Paris / Rome",         "3600"},
  {"UTC+02:00 Athens / Helsinki / Cairo / Jerusalem", "7200"},
  {"UTC+03:00 Moscow / Istanbul / Riyadh",   "10800"},
  {"UTC+03:30 Tehran",                        "12600"},
  {"UTC+04:00 Dubai / Baku",                  "14400"},
  {"UTC+04:30 Kabul",                         "16200"},
  {"UTC+05:00 Karachi / Tashkent",            "18000"},
  {"UTC+05:30 India / Colombo",               "19800"},
  {"UTC+05:45 Kathmandu",                     "20700"},
  {"UTC+06:00 Dhaka / Almaty",                "21600"},
  {"UTC+06:30 Yangon",                        "23400"},
  {"UTC+07:00 Bangkok / Jakarta / Hanoi",     "25200"},
  {"UTC+08:00 Beijing / Singapore / Perth",   "28800"},
  {"UTC+09:00 Tokyo / Seoul",                 "32400"},
  {"UTC+09:30 Adelaide / Darwin",             "34200"},
  {"UTC+10:00 Sydney / Guam",                 "36000"},
  {"UTC+11:00 Vladivostok / Solomon Is.",     "39600"},
  {"UTC+12:00 Auckland / Fiji",               "43200"},
  {"UTC+13:00 Tonga / Samoa",                 "46800"},
  {"UTC+14:00 Kiribati (Line Islands)",       "50400"}
};

const int TZ_COUNT = sizeof(TZ_OPTIONS) / sizeof(TZ_OPTIONS[0]);

// ---------------------------------------------------
void rotateTurns(int turns) {
  Serial.printf("Rotating %d turns\n", turns);
  for (int i = 0; i < turns; i++) {
    myServo.write(120);
    delay(TURN_TIME_MS);
    myServo.write(90);
    delay(300);
  }
}

// ---------------------------------------------------
bool isNightTime(int hour) {
  if (!NIGHT_MODE) return false;
  if (NIGHT_START_HOUR > NIGHT_END_HOUR) {
    return (hour >= NIGHT_START_HOUR || hour < NIGHT_END_HOUR);
  }
  return (hour >= NIGHT_START_HOUR && hour < NIGHT_END_HOUR);
}

// ---------------------------------------------------
// Serial commands (wifi_reset)
// ---------------------------------------------------
void handleSerialCommands() {
  if (!Serial.available()) return;

  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toLowerCase();

  if (cmd == "wifi_reset") {
    Serial.println("Serial command: WIFI RESET");

    prefs.begin("sys", false);
    prefs.putBool("wifiCleared", true);
    prefs.end();

    Serial.println("Erasing WiFi credentials...");
    wm.resetSettings();
    delay(1000);

    Serial.println("Restarting...");
    ESP.restart();
  }
  else if (cmd == "rotate_now") {
    int turns = timeClient.getHours() % 12;
    if (turns == 0) turns = 12;
    Serial.println("Manual rotation requested");
    rotateTurns(turns);
  }
}

// ---------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(1200);
  Serial.println("\nServo Clock starting...");

  // ---- Servo setup ----
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);
  myServo.setPeriodHertz(50);
  myServo.attach(servoPin, 500, 2400);
  myServo.write(90);

  // ---- WiFiManager ----
  wm.setDebugOutput(true);
  wm.setParamsPage(true);

  wm.addParameter(&nightModeParam);
  wm.addParameter(&halfHourParam);
  wm.addParameter(&nightStartParam);
  wm.addParameter(&nightEndParam);
  wm.addParameter(&tzParam);

  // ---- Custom HTML ----
  String customHtml =
    "<style>"
    "body{font-family:Arial;}"
    "label{font-weight:bold;margin:12px 0 4px;display:block;}"
    "select{width:100%;padding:8px;font-size:16px;}"
    "</style>"
    "<label>Timezone</label>"
    "<select onchange='document.getElementById(\"tz\").value=this.value'>";

  for (int i = 0; i < TZ_COUNT; i++) {
    customHtml += "<option value=\"";
    customHtml += TZ_OPTIONS[i].value;
    customHtml += "\"";
    if (strcmp(TZ_OPTIONS[i].value, tzValue) == 0) customHtml += " selected";
    customHtml += ">";
    customHtml += TZ_OPTIONS[i].label;
    customHtml += "</option>";
  }

  customHtml += "</select><br>";

  wm.setCustomHeadElement(customHtml.c_str());

  if (!wm.autoConnect("BambuFan-Setup")) {
    Serial.println("WiFi failed → restarting");
    ESP.restart();
  }

  Serial.println("WiFi connected");
  Serial.println(WiFi.localIP());

  // ---- Load params ----
  timeZoneOffset   = atol(tzParam.getValue());
  NIGHT_MODE       = atoi(nightModeParam.getValue());
  HALF_HOUR_ROTATE = atoi(halfHourParam.getValue());
  NIGHT_START_HOUR = atoi(nightStartParam.getValue());
  NIGHT_END_HOUR   = atoi(nightEndParam.getValue());

  // ---- NTP ----
  timeClient.begin();
  timeClient.setTimeOffset(timeZoneOffset);
  timeClient.setUpdateInterval(1800000);

  Serial.println("Clock ready.");
  Serial.println("Commands:");
  Serial.println("  rotate_now");
  Serial.println("  wifi_reset");
}

// ---------------------------------------------------
void loop() {
  timeClient.update();

  int hour   = timeClient.getHours();
  int minute = timeClient.getMinutes();

  if (minute == 0 && hour != lastHour) {
    if (!isNightTime(hour)) {
      int turns = hour % 12;
      if (turns == 0) turns = 12;
      rotateTurns(turns);
    }
    lastHour = hour;
  }

  if (HALF_HOUR_ROTATE && minute == 30 && hour != lastHalfHour) {
    if (!isNightTime(hour)) rotateTurns(1);
    lastHalfHour = hour;
  }

  if (millis() - lastPrintTime > PRINT_INTERVAL) {
    Serial.println(timeClient.getFormattedTime());
    lastPrintTime = millis();
  }

  handleSerialCommands();
  delay(980);
}
