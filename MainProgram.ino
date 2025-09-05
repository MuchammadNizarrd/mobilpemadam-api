#include <ESP32Servo.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

#define SDA_PIN 14
#define SCL_PIN 12
#define DHTPIN  13
#define DHTTYPE DHT22

// GPIO pins for the 5 flame sensors
const int flameSensorPins[5] = {16, 17, 18, 19, 21};

// GPIO pins for the two servo motors
const int scanningServoPin = 22;  // Servo yang sweeping
const int targetingServoPin = 23; // Servo penunjuk api

// Relay
const int relayPin = 5;   // Pin kontrol relay

const int mq2Pin = 4;      // Pin analog untuk sensor MQ-2
const int buzzerPin = 15;    // Pin digital untuk buzzer

// Thresholds
const int gasThreshold = 1200;    // Nilai batas deteksi gas
const float tempThreshold = 35.0; // Nilai batas suhu (dalam Celsius)

Servo scanningServo;
Servo targetingServo;

// Sweep parameters
const int sweepStartAngle = 0;
const int sweepEndAngle = 180;
const int sweepStep = 5;
const int sweepDelay = 100;

// Sensor offsets
const int sensorOffsets[5] = {-40, -20, 0, 20, 40};

// Detection flags
bool flameDetected = false;
bool gasDetected = false;
bool tempDetected = false;
int lastScanAngle = 0;

//inisialisasi dht dan LCD
DHT dht(DHTPIN, DHTTYPE);
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1  // Reset tidak digunakan
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

void setup() {
  Serial.begin(115200);
  Wire.begin(SDA_PIN, SCL_PIN);
  Serial.println("Starting Flame Sensor with Dual Servo and Relay...");

  // Inisialisasi OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("OLED gagal diinisialisasi"));
    while (true);  // Berhenti di sini jika gagal
  }
    // Tampilan awal
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Inisialisasi...");
  display.display();
  delay(1000);

// Inisialisasi DHT22
  dht.begin();

  // Setup relay
  pinMode(relayPin, OUTPUT);
  digitalWrite(relayPin, HIGH); // OFF (karena relay aktif LOW)

  //setup mq2 dan buzzer
  pinMode(buzzerPin, OUTPUT);  // Set buzzer sebagai output
  Serial.println("Sistem Deteksi Gas MQ-2");
  Serial.println("Menunggu sensor melakukan kalibrasi...");
  //kalibrasi mq2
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
  // Baca nilai dari sensor MQ-2
  int gasValue = analogRead(mq2Pin);
  
  //dht22
  float suhu = dht.readTemperature();
  float kelembapan = dht.readHumidity();

  // Periksa validitas pembacaan DHT
  if (isnan(suhu) || isnan(kelembapan)) {
    Serial.println("Error membaca DHT22!");
    return;
  }

  // Update detection flags
  gasDetected = (gasValue > gasThreshold);
  tempDetected = (suhu > tempThreshold);

  // Tampilkan nilai pada Serial Monitor
  Serial.print("Nilai Gas: ");
  Serial.print(gasValue);
  Serial.print(" | Suhu: ");
  Serial.print(suhu);
  Serial.print(" °C | Kelembapan: ");
  Serial.print(kelembapan);
  Serial.println(" %");

  // Tampilkan status deteksi
  Serial.print("Status - Gas: ");
  Serial.print(gasDetected ? "TERDETEKSI" : "NORMAL");
  Serial.print(" | Suhu: ");
  Serial.print(tempDetected ? "TINGGI" : "NORMAL");
  Serial.print(" | Api: ");
  Serial.println(flameDetected ? "TERDETEKSI" : "TIDAK");

  // Tampilkan ke OLED
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("SISTEM DETEKSI KEBAKARAN");
  display.print("Suhu: ");
  display.print(suhu);
  display.print(" C ");
  display.println(tempDetected ? "(TINGGI)" : "(OK)");
  display.print("Kelembapan: ");
  display.print(kelembapan);
  display.println(" %");
  display.print("Gas: ");
  display.print(gasValue);
  display.print(" ");
  display.println(gasDetected ? "(BAHAYA)" : "(OK)");
  display.print("Api: ");
  display.println(flameDetected ? "TERDETEKSI" : "TIDAK");
  
  // Status pompa
  display.print("Pompa: ");
  display.println(isPumpActive() ? "AKTIF" : "MATI");
  display.display();

  // Handle alarm berdasarkan kondisi
  handleAlarms();

  // Flame detection and servo control
  if (!flameDetected) {
    // Sweep servo dan cari api
    flameDetected = scanAndDetect();
  } else {
    // Api sudah terdeteksi, periksa apakah masih ada
    if (!isFlameStillDetected()) {
      Serial.println("🔥 Api hilang. Lanjut sweeping ulang.");
      flameDetected = false;
      targetingServo.write(90);  // Kembalikan ke tengah
    }
  }

  // Control pump based on all three conditions
  controlPump();

  delay(500);
}

bool scanAndDetect() {
  // Sweep dari 0 ke 180
  for (int angle = sweepStartAngle; angle <= sweepEndAngle; angle += sweepStep) {
    scanningServo.write(angle);
    lastScanAngle = angle;
    delay(sweepDelay);

    int flame = checkFlameAtAngle(angle);
    if (flame >= 0) {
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
  return false;
}

// Function to control pump based on all three conditions
void controlPump() {
  if (flameDetected && gasDetected && tempDetected) {
    // Semua kondisi terpenuhi - aktifkan pompa
    digitalWrite(relayPin, LOW); // ON (relay aktif LOW)
    Serial.println("🚨 POMPA AKTIF - Semua kondisi bahaya terdeteksi!");
  } else {
    // Tidak semua kondisi terpenuhi - matikan pompa
    digitalWrite(relayPin, HIGH); // OFF
    if (flameDetected || gasDetected || tempDetected) {
      Serial.println("⚠️ POMPA MATI - Kondisi tidak lengkap untuk aktivasi");
      Serial.println("   Diperlukan: Api + Gas Tinggi + Suhu Tinggi");
    }
  }
}

// Function to check if pump is active
bool isPumpActive() {
  return (digitalRead(relayPin) == LOW);
}

// Handle different types of alarms
void handleAlarms() {
  if (flameDetected && gasDetected && tempDetected) {
    // Semua bahaya terdeteksi - sirine darurat
    emergencyAlarm();
  } else if (flameDetected) {
    // Hanya api terdeteksi
    fireAlarm();
  } else if (gasDetected) {
    // Hanya gas terdeteksi
    gasAlarm();
  } else if (tempDetected) {
    // Hanya suhu tinggi
    tempAlarm();
  } else {
    // Tidak ada bahaya
    noTone(buzzerPin);
    digitalWrite(buzzerPin, LOW);
  }
}

// Sirine darurat untuk semua kondisi bahaya
void emergencyAlarm() {
  // Pola sirine darurat yang lebih intens
  for (int i = 0; i < 3; i++) {
    tone(buzzerPin, 2000, 200);
    delay(200);
    tone(buzzerPin, 1000, 200);
    delay(200);
  }
}

// Sirine kebakaran
void fireAlarm() {
  // Nada naik
  for (int freq = 500; freq <= 2000; freq += 20) {
    tone(buzzerPin, freq);
    delay(1);
  }
  // Nada turun
  for (int freq = 2000; freq >= 500; freq -= 20) {
    tone(buzzerPin, freq);
    delay(1);
  }
}

// Sirine gas (fire truck siren)
void gasAlarm() {
  // Naik perlahan dari 400 Hz ke 1200 Hz (WEUUU)
  for (int freq = 400; freq <= 1200; freq += 10)  {
    tone(buzzerPin, freq);
    delay(3);
  }
  // Turun perlahan dari 1200 Hz ke 400 Hz (UUUUU)
  for (int freq = 1200; freq >= 400; freq -= 10) {
    tone(buzzerPin, freq);
    delay(3);
  }
}

// Sirine suhu tinggi
void tempAlarm() {
  // Beep pattern untuk suhu tinggi
  for (int i = 0; i < 2; i++) {
    tone(buzzerPin, 1500, 300);
    delay(300);
    noTone(buzzerPin);
    delay(200);
  }
}