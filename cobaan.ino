//setup include
#include <ESP32Servo.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include "all_frames.h"
#include "sleep.h"


//define pins 
#define DHTPIN  13
#define DHTTYPE DHT22
// GPIO pins for the 5 flame sensors
const int flameSensorPins[5] = {21, 19, 18, 17, 16};
// GPIO pins for the two servo motors
const int scanningServoPin = 22;  // Servo yang sweeping
const int targetingServoPin = 23; // Servo penunjuk api
// Relay
const int relayPin = 5;   // Pin kontrol relay
const int mq2Pin = 4;      // Pin analog untuk sensor MQ-2
const int buzzerPin = 15;    // Pin digital untuk buzzer

//for oled 1
#define SDA_PIN 14
#define SCL_PIN 12


//for oled 2
#define SDA_PIN2 27
#define SCL_PIN2 26


//batas ambang gas
const int gasThreshold = 1000;  // Nilai batas deteksi gas

Servo scanningServo;
Servo targetingServo;

// Sweep parameters for servo
const int sweepStartAngle = 0;
const int sweepEndAngle = 180;
const int sweepStep = 5;
const int sweepDelay = 100;

// Sensor offsets
const int sensorOffsets[5] = {-40, -20, 0, 20, 40};

bool flameDetected = false;
int lastScanAngle = 0;
//inisialisasi dht dan LCD
DHT dht(DHTPIN, DHTTYPE);

//oled settings(mata racing)
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1  // Reset tidak digunakan

//Display addresses - both can use the same address (0x3C) because they're on different I2C buses
#define OLED_ADDRESS 0x3C

//DELAY FOR EMOTE
#define FRAME_DELAY 42  // ~24FPS

// Create two I2C interfaces
TwoWire I2Cone = TwoWire(0); // First I2C bus
TwoWire I2Ctwo = TwoWire(1); // Second I2C bus

// Create two display objects
Adafruit_SSD1306 emoteDisplay(SCREEN_WIDTH, SCREEN_HEIGHT, &I2Cone, OLED_RESET);
Adafruit_SSD1306 infoDisplay(SCREEN_WIDTH, SCREEN_HEIGHT, &I2Ctwo, OLED_RESET);

void setup() {
  Serial.begin(115200);

  // Initialize both I2C buses with their respective pins
  I2Cone.begin(SDA_PIN, SCL_PIN);
  I2Ctwo.begin(SDA_PIN2, SCL_PIN2);
  Serial.println("Starting Flame Sensor with Dual Servo, Relay, and Dual OLED...");


  // Initialize emote OLED display on first I2C bus
  if (!emoteDisplay.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println(F("Emote OLED display initialization failed"));
    while (true);  // Stop here if failed
  }
  
  // Initialize info OLED display on second I2C bus
  if (!infoDisplay.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println(F("Info OLED display initialization failed"));
    while (true);  // Stop here if failed
  }

    // inisialisasi display untuk oled 1 dan 2
  emoteDisplay.clearDisplay();
  emoteDisplay.setTextSize(1);
  emoteDisplay.setTextColor(SSD1306_WHITE);
  emoteDisplay.setCursor(0, 0);
  emoteDisplay.println("Emote Display");
  emoteDisplay.println("Initializing...");
  emoteDisplay.println("ALAT PEMADAM API OTOMATIS");
  emoteDisplay.display();
  
  infoDisplay.clearDisplay();
  infoDisplay.setTextSize(1);
  infoDisplay.setTextColor(SSD1306_WHITE);
  infoDisplay.setCursor(0, 0);
  infoDisplay.println("Sensor Display");
  infoDisplay.println("Initializing...");
  infoDisplay.println("BY: TIM NAGA. SIAPPPP");
  infoDisplay.display();
  
  delay(2000);


// Inisialisasi DHT22
  dht.begin();

  // Setup relay
  pinMode(relayPin, OUTPUT);
  digitalWrite(relayPin, HIGH); // OFF (karena relay aktif LOW)

  //setup mq2 dan buzzer
  pinMode(buzzerPin, OUTPUT);  // Set buzzer sebagai output
  Serial.println("Sistem Deteksi Gas MQ-2");
  Serial.println("Menunggu sensor melakukan kalibrasi...");
  // Berikan waktu untuk sensor melakukan kalibrasi
  delay(10000);
  Serial.println("Kalibrasi selesai!");
  Serial.println("Sistem siap memantau gas.");

  //flame dan servo
  for (int i = 0; i < 5; i++) {
    pinMode(flameSensorPins[i], INPUT);
  }

  scanningServo.setPeriodHertz(50);
  targetingServo.setPeriodHertz(50);

  scanningServo.attach(scanningServoPin);
  targetingServo.attach(targetingServoPin);

  scanningServo.write(sweepStartAngle);
  targetingServo.write(90);
  delay(1000);
}

void loop() {
    //dht22
  float suhu = dht.readTemperature();
  float kelembapan = dht.readHumidity();
  // Baca nilai dari sensor MQ-2
  int nilaigas = analogRead(mq2Pin);
  // Tampilkan nilai gas pada Serial Monitor
  Serial.print("Nilai Gas: ");
  Serial.println(nilaigas);

    // Tampilkan ke Serial
  Serial.print("Suhu: ");
  Serial.print(suhu);
  Serial.print(" °C | Kelembapan: ");
  Serial.print(kelembapan);
  Serial.println(" %");

  // Tampilkan ke OLED
  updateEmoteDisplay(nilaigas);
  updateInfoDisplay(suhu, kelembapan, nilaigas);


  // Periksa apakah nilai gas melebihi ambang batas
  if (nilaigas > gasThreshold) {
    // Gas terdeteksi
    Serial.println("PERINGATAN: Gas Terdeteksi!");
    fireTruckSiren(); // Jalankan sirine gas saat gas melebihi threshold
  } else {
    // Tidak ada gas yang terdeteksi
    noTone(buzzerPin);   // Matikan sirine
    digitalWrite(buzzerPin, LOW);   // Pastikan buzzer mati
  }
  
  // Tunggu sebentar sebelum pembacaan berikutnya
  delay(500);

  if (!flameDetected) {
    // Sweep servo dan cari api
    flameDetected = scanAndDetect();
  } else {
    // Api sudah terdeteksi, jangan gerakkan scanningServo
    if (!isFlameStillDetected()) {
      Serial.println("🔥 Api hilang. Lanjut sweeping ulang.");
      digitalWrite(relayPin, HIGH); // Matikan relay
      flameDetected = false;
      targetingServo.write(90);  // Kembalikan ke tengah
    }
  }

  delay(200);
}

bool scanAndDetect() {
  // Sweep dari 0 ke 180
  for (int angle = sweepStartAngle; angle <= sweepEndAngle; angle += sweepStep) {
    scanningServo.write(angle);
    lastScanAngle = angle;
    delay(sweepDelay);

    int flame = checkFlameAtAngle(angle);
    if (flame >= 0) {
      activateRelay(); // Aktifkan relay saat api terdeteksi
      kebakaran(); // Jalankan sirine kebakaran saat api terdeteksi
      return true;
    }
  }

  // Sweep balik dari 180 ke 0
  for (int angle = sweepEndAngle; angle >= sweepStartAngle; angle -= sweepStep) {
    scanningServo.write(angle);
    lastScanAngle = angle;
    delay(sweepDelay);

    int flame = checkFlameAtAngle(angle);
    if (flame >= 0) {
      activateRelay(); // Aktifkan relay saat api terdeteksi
      kebakaran(); // Jalankan sirine kebakaran saat api terdeteksi
      return true;
    }
  }

  return false;
}

int checkFlameAtAngle(int angle) {
  for (int i = 0; i < 5; i++) {
    if (digitalRead(flameSensorPins[i]) == HIGH) {
      int targetAngle = constrain(angle + sensorOffsets[i], 0, 180);
      targetingServo.write(targetAngle);
      Serial.printf("🔥 Flame detected by sensor %d at angle %d → targeting %d\n", i, angle, targetAngle);
      return i;
    }
  }
  return -1;
}

bool isFlameStillDetected() {
  for (int i = 0; i < 5; i++) {
    if (digitalRead(flameSensorPins[i]) == HIGH) {
      return true;
    }
  }
  noTone(buzzerPin); // Matikan sirine saat api hilang
  return false;
}

// Function to activate relay
void activateRelay() {
  digitalWrite(relayPin, LOW); // ON (relay aktif LOW)
  Serial.println("🚨 Relay activated - Fire suppression system ON");
}
//ALARM JIKA GAS MELEBIHI TRESHOLD
void fireTruckSiren() {
  // Naik perlahan dari 400 Hz ke 1200 Hz (WEUUU)
  for (int freq = 400; freq <= 1200; freq += 5) {
    tone(buzzerPin, freq);
    delay(2);  // Semakin kecil, semakin cepat naik
  }

  // Turun perlahan dari 1200 Hz ke 400 Hz (UUUUU)
  for (int freq = 1200; freq >= 400; freq -= 5) {
    tone(buzzerPin, freq);
    delay(2);
  }
}
//ALARM KEBAKARAN
void kebakaran(){
  // Nada naik
  for (int freq = 500; freq <= 2000; freq += 10) {
    tone(buzzerPin, freq);
    delay(1);
  }

  // Nada turun
  for (int freq = 500; freq >= 1800; freq -= 10) {
    tone(buzzerPin, freq);
    delay(1);
  }
}

void updateEmoteDisplay(int nilaigas){
  static unsigned long lastFrameTime = 0;
  static int currentFrame = 0;
  static int currentSleepFrame = 0;
  unsigned long currentTime = millis();
  // Atur threshold berdasarkan eksperimen (contoh: >400 = ada gas)
  if (nilaigas > gasThreshold)
  {
    // Tampilkan animasi "tidur" (karena gas terdeteksi)
    if (currentTime - lastFrameTime >= FRAME_DELAY) {
      lastFrameTime = currentTime;
      emoteDisplay.clearDisplay();
      emoteDisplay.drawBitmap(0, 0, sleepFrames[currentSleepFrame], SLEEP_FRAME_WIDTH, SLEEP_FRAME_HEIGHT, SSD1306_WHITE);
      emoteDisplay.display();
      currentSleepFrame = (currentSleepFrame + 1) % SLEEP_TOTAL_FRAMES;
    }
  } else {
    // Tampilkan animasi normal
    if (currentTime - lastFrameTime >= FRAME_DELAY) {
      lastFrameTime = currentTime;
      emoteDisplay.clearDisplay();
      emoteDisplay.drawBitmap(0, 0, frames[currentFrame], FRAME_WIDTH, FRAME_HEIGHT, SSD1306_WHITE);
      emoteDisplay.display();
      currentFrame = (currentFrame + 1) % TOTAL_FRAMES;
    }
  }

  delay(50);
}

void updateInfoDisplay(float suhu, float kelembapan, int nilaigas) {
  infoDisplay.clearDisplay();
  infoDisplay.setTextSize(1);
  infoDisplay.setTextColor(SSD1306_WHITE);
  infoDisplay.setCursor(0, 0);
  
  infoDisplay.println("MEMBACA SELURUH SENSOR:");
  infoDisplay.println();
  
  // Temperature
  infoDisplay.print("Suhu: ");
  infoDisplay.print(suhu);
  infoDisplay.println(" C");
  
  // Humidity
  infoDisplay.print("Kelembapan: ");
  infoDisplay.print(kelembapan);
  infoDisplay.println(" %");
  
  // Gas Value
  infoDisplay.print("Nilai Gas: ");
  infoDisplay.print(nilaigas);
  infoDisplay.println(" ppm");
  
  // Status information
  infoDisplay.println();
  infoDisplay.print("Status: ");
  
  if (nilaigas > gasThreshold) {
    infoDisplay.println("GAS ALERT!");
  } else if (flameDetected) {
    infoDisplay.println("FIRE DETECTED!");
  } else {
    infoDisplay.println("NORMAL");
  }
  
  infoDisplay.display();
}
