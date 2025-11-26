/*************** BLYNK TEMPLATE CONFIG *****************/
#define BLYNK_TEMPLATE_ID "TMPL3SY4SjGgQ"
#define BLYNK_TEMPLATE_NAME "Air Quality Monitoring"
#define BLYNK_AUTH_TOKEN "n2DP6sq4NDIvJeUG_vKzekruLGuuGGXl"

/*************** LIBRARIES *****************************/
#include <WiFi.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <BlynkSimpleEsp32.h>

/*************** LCD SETUP ******************************/
LiquidCrystal_I2C lcd(0x27, 16, 2);  // change to 0x3F if needed

/*************** PIN CONFIG *****************************/
#define MQ135_PIN 34   // ADC-capable pin
#define BUZZER_PIN 26

/*************** WIFI CONFIG ****************************/
char ssid[] = "SIDDHARTHA 2GHZ";
char pass[] = "31052001";

/*************** VARIABLES ******************************/
BlynkTimer timer;
int buzzerThreshold = 150;  // default in AQI units (0..500)

// Simulation & manual override
bool useSimAQ = false;
int simAQ = 0;
bool manualBuzzerOverride = false;
bool manualBuzzerState = false;

/*************** ADC SETUP *****************************/
void setupADC() {
  analogReadResolution(12);                 // 0..4095
  analogSetPinAttenuation(MQ135_PIN, ADC_11db); // full range ~0..3.6V
}

/*************** MQ-135 READ & PROCESS *****************/
int readMQ135Raw() {
  const int samples = 8;
  long sum = 0;
  for (int i = 0; i < samples; ++i) {
    sum += analogRead(MQ135_PIN);
    delay(10);
  }
  int raw = (int)(sum / samples);
  if (raw < 0) raw = 0;
  if (raw > 4095) raw = 4095;
  return raw;
}

int mapToAQI(int raw) {
  long v = map(raw, 0, 4095, 0, 500);
  if (v < 0) v = 0;
  if (v > 500) v = 500;
  return (int)v;
}

String getAQStatus(int aqi) {
  if (aqi <= 50) return "Good";
  if (aqi <= 100) return "Moderate";
  if (aqi <= 200) return "Unhealthy";
  if (aqi <= 300) return "VeryUnhealthy";
  return "Hazardous";
}

/*************** SEND DATA TO LCD + BLYNK **************/
void sendData() {
  int rawGas = readMQ135Raw();
  int measuredAQI = mapToAQI(rawGas);

  int aqi = useSimAQ ? simAQ : measuredAQI;
  if (aqi < 0) aqi = 0;
  if (aqi > 500) aqi = 500;

  String status = getAQStatus(aqi);

  // LCD: show AQI and RAW
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("AQI:");
  lcd.print(aqi);
  lcd.setCursor(0, 1);
  lcd.print("RAW:");
  lcd.print(rawGas);

  // Blynk writes (numeric)
  Blynk.virtualWrite(V0, rawGas);        // gas raw 0..4095
  Blynk.virtualWrite(V1, aqi);           // AQI 0..500
  Blynk.virtualWrite(V2, buzzerThreshold);// threshold value
  Blynk.virtualWrite(V4, status);        // optional status text (V4)
  // Buzzer state (respect manual override)
  if (manualBuzzerOverride) {
    digitalWrite(BUZZER_PIN, manualBuzzerState ? HIGH : LOW);
    Blynk.virtualWrite(V3, manualBuzzerState ? 1 : 0);
  } else {
    bool on = (aqi > buzzerThreshold);
    digitalWrite(BUZZER_PIN, on ? HIGH : LOW);
    Blynk.virtualWrite(V3, on ? 1 : 0);
  }

  // Serial debug
  Serial.print("RAW=");
  Serial.print(rawGas);
  Serial.print(" MEAS_AQI=");
  Serial.print(measuredAQI);
  Serial.print(" USED_AQI=");
  Serial.print(aqi);
  Serial.print(" TH=");
  Serial.println(buzzerThreshold);
}

/*************** BLYNK WRITE HANDLERS *******************/
// Change buzzer threshold (AQI units) from app (V2)
BLYNK_WRITE(V2) {
  int v = param.asInt();
  if (v < 0) v = 0;
  if (v > 500) v = 500;
  buzzerThreshold = v;
  Serial.print("New buzzer threshold = ");
  Serial.println(buzzerThreshold);
}

// Manual buzzer override (V7) - push button or switch (1=ON,0=OFF)
BLYNK_WRITE(V7) {
  int v = param.asInt();
  manualBuzzerOverride = (v == 1);
  manualBuzzerState = (v == 1);
  Serial.print("Manual override: ");
  Serial.print(manualBuzzerOverride);
  Serial.print(" state=");
  Serial.println(manualBuzzerState);
  digitalWrite(BUZZER_PIN, manualBuzzerState ? HIGH : LOW);
  Blynk.virtualWrite(V3, manualBuzzerState ? 1 : 0);
}

// Simulate AQ toggle (V9) - switch 1=use simulated value
BLYNK_WRITE(V9) {
  useSimAQ = (param.asInt() == 1);
  Serial.print("useSimAQ = ");
  Serial.println(useSimAQ);
}

// Slider to set simulated AQ value (V8)
BLYNK_WRITE(V8) {
  int v = param.asInt();
  if (v < 0) v = 0;
  if (v > 500) v = 500;
  simAQ = v;
  Serial.print("simAQ = ");
  Serial.println(simAQ);
}

/*************** SETUP ***********************************/
void setup() {
  Serial.begin(115200);
  delay(50);

  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("MQ135 Air Monitor");

  setupADC();

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  // first immediate reading
  sendData();
  timer.setInterval(5000L, sendData); // every 5 seconds
}

/*************** LOOP *************************************/
void loop() {
  Blynk.run();
  timer.run();
}
