//setup include
#include <ESP32Servo.h>      // Library untuk mengontrol servo motor dengan ESP32
#include <Wire.h>            // Library untuk komunikasi I2C
#include <Adafruit_GFX.h>    // Library untuk grafik display OLED
#include <Adafruit_SSD1306.h> // Library untuk kontrol display OLED SSD1306
#include <DHT.h>             // Library untuk sensor suhu dan kelembapan DHT

//define pins dht
#define DHTPIN  13           // Pin GPIO yang terhubung ke sensor DHT
#define DHTTYPE DHT22        // Tipe sensor DHT yang digunakan (DHT22/AM2302)

// GPIO pins for the 5 flame sensors
int flameSensorPins[5] = {21, 19, 18, 17, 16}; // Array pin untuk 5 sensor api

// GPIO pins for the two servo motors
int scanningServoPin = 22;   // Servo yang melakukan gerakan scanning/sweeping
int targetingServoPin = 23;  // Servo yang menunjuk ke arah api terdeteksi

// Relay, MQ2, dan Buzzer
int relayPin = 35;            // Pin kontrol relay untuk sistem pemadam
int mq2Pin = 4;              // Pin analog untuk sensor gas MQ-2
int buzzerPin = 25;          // Pin kontrol buzzer untuk alarm suhu

//for info display only
#define SDA_PIN 12           // Pin SDA untuk I2C OLED (display informasi)
#define SCL_PIN 14           // Pin SCL untuk I2C OLED (display informasi)

// ========== THRESHOLD SETTINGS ==========
const int gasThreshold = 1000;      // Nilai batas deteksi gas (ambang bahaya)
const float tempThreshold = 35.0;   // Nilai batas monitor suhu dalam Celsius
// ========================================

DHT dht(DHTPIN, DHTTYPE);    // Objek DHT sensor

Servo scanningServo;         // Objek servo untuk scan area
Servo targetingServo;        // Objek servo untuk mengarah ke api

// Sweep parameters for servo
const int sweepStartAngle = 0;    // Sudut awal untuk gerakan sweep servo
const int sweepEndAngle = 180;    // Sudut akhir untuk gerakan sweep servo
const int sweepStep = 5;          // Langkah perubahan sudut saat sweep
const int sweepDelay = 100;       // Delay antar perubahan sudut (ms)

// Sensor offsets
const int sensorOffsets[5] = {-40, -20, 0, 20, 40}; // Offset sudut untuk masing-masing sensor api

// ========== STATUS VARIABLES ==========
bool flameDetected = false;       // Status deteksi api (true jika terdeteksi)
bool gasDetected = false;         // Status deteksi gas berbahaya
bool tempDetected = false;        // Status deteksi suhu tinggi (trigger buzzer)
bool fireSuppressionActive = false; // Status sistem pemadam aktif
bool buzzerActive = false;        // Status buzzer aktif
int lastScanAngle = 0;           // Sudut scan terakhir
// =====================================

//oled settings (info display only)
#define SCREEN_WIDTH 128     // Lebar layar OLED dalam piksel
#define SCREEN_HEIGHT 64     // Tinggi layar OLED dalam piksel
#define OLED_RESET -1        // Reset tidak digunakan (-1)

//Display address
#define OLED_ADDRESS 0x3C    // Alamat I2C untuk display OLED

// Create single I2C interface
TwoWire I2Cone = TwoWire(0); // Antarmuka I2C (bus 0)

// Create single display object
Adafruit_SSD1306 infoDisplay(SCREEN_WIDTH, SCREEN_HEIGHT, &I2Cone, OLED_RESET);  // Display untuk informasi sensor

void setup() {
  Serial.begin(115200);      // Inisialisasi komunikasi serial dengan baud rate 115200

  // Initialize I2C bus with pins
  I2Cone.begin(SDA_PIN, SCL_PIN);    // Mulai I2C bus dengan pin yang ditentukan
  Serial.println("Starting Enhanced Fire Suppression System..."); // Pesan inisialisasi

  // Initialize info OLED display
  if (!infoDisplay.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) { // Inisialisasi display info
    Serial.println(F("OLED display initialization failed")); // Pesan error jika gagal
    while (true);  // Berhenti program jika display gagal diinisialisasi
  }

  // inisialisasi display
  infoDisplay.clearDisplay();                  // Bersihkan display info
  infoDisplay.setTextSize(1);                  // Set ukuran teks ke 1
  infoDisplay.setTextColor(SSD1306_WHITE);     // Set warna teks ke putih
  infoDisplay.setCursor(0, 0);                 // Set posisi kursor ke (0,0)
  infoDisplay.println("MONITOR SENSOR");       // Tulis teks ke buffer display
  infoDisplay.println("BY TIM NAGA");          // Tulis teks ke buffer display
  infoDisplay.println("FIRE + GAS = RELAY");   // Tulis teks ke buffer display
  infoDisplay.println("TEMP = BUZZER");        // Tulis teks ke buffer display
  infoDisplay.display();                       // Tampilkan buffer ke layar
  
  delay(2000);                                 // Delay 2 detik agar pesan dapat dibaca

  // Inisialisasi DHT22
  dht.begin();                                 // Memulai komunikasi dengan sensor DHT

  // Setup relay
  pinMode(relayPin, OUTPUT);                   // Set pin relay sebagai output
  digitalWrite(relayPin, HIGH);                // OFF (karena relay aktif LOW)

  // Setup buzzer
  pinMode(buzzerPin, OUTPUT);                  // Set pin buzzer sebagai output
  digitalWrite(buzzerPin, HIGH);                // OFF buzzer

  // Setup MQ2
  Serial.println("Sistem Deteksi Api dan Gas"); // Pesan inisialisasi sistem
  Serial.println("Menunggu sensor melakukan kalibrasi..."); // Informasi kalibrasi
  // Berikan waktu untuk sensor melakukan kalibrasi
  delay(10000);                                // Delay 10 detik untuk kalibrasi sensor gas
  Serial.println("Kalibrasi selesai!");        // Pesan selesai kalibrasi
  Serial.println("Sistem siap memantau api, gas, dan suhu."); // Pesan sistem siap

  //flame dan servo
  for (int i = 0; i < 5; i++) {                // Iterasi untuk tiap sensor api
    pinMode(flameSensorPins[i], INPUT);        // Set semua pin sensor api sebagai input
  }

  scanningServo.setPeriodHertz(50);            // Set frekuensi PWM untuk servo scanning
  targetingServo.setPeriodHertz(50);           // Set frekuensi PWM untuk servo targeting

  scanningServo.attach(scanningServoPin);      // Hubungkan servo scanning ke pin yang sesuai
  targetingServo.attach(targetingServoPin);    // Hubungkan servo targeting ke pin yang sesuai

  scanningServo.write(sweepStartAngle);        // Set servo scanning ke posisi awal
  targetingServo.write(90);                    // Set servo targeting ke posisi tengah
  delay(1000);                                 // Delay 1 detik untuk pergerakan servo
}

void loop() {
  // ========== BACA SEMUA SENSOR ==========
  float suhu = dht.readTemperature();          // Baca suhu dari sensor DHT
  float kelembapan = dht.readHumidity();       // Baca kelembapan dari sensor DHT
  int nilaigas = analogRead(mq2Pin);           // Baca nilai analog dari sensor gas MQ-2
  
  // ========== UPDATE STATUS DETEKSI ==========
  gasDetected = (nilaigas > gasThreshold);     // Update status deteksi gas
  tempDetected = (suhu > tempThreshold);       // Update status deteksi suhu tinggi
  
  // ========== KONTROL BUZZER BERDASARKAN SUHU ==========
  if (tempDetected && !buzzerActive) {
    digitalWrite(buzzerPin, HIGH);             // Aktifkan buzzer
    buzzerActive = true;
    Serial.println("🚨 BUZZER AKTIF - SUHU TINGGI TERDETEKSI!");
  } else if (!tempDetected && buzzerActive) {
    digitalWrite(buzzerPin, LOW);              // Matikan buzzer
    buzzerActive = false;
    Serial.println("✅ BUZZER DIMATIKAN - SUHU NORMAL");
  }
  
  // ========== TAMPILKAN DATA KE SERIAL ==========
  Serial.print("Suhu: ");                      // Label suhu
  Serial.print(suhu);                          // Tampilkan nilai suhu
  Serial.print("°C | Kelembapan: ");           // Label kelembapan
  Serial.print(kelembapan);                    // Tampilkan nilai kelembapan
  Serial.print("% | Gas: ");                   // Label gas
  Serial.println(nilaigas);                    // Tampilkan nilai gas
  
  // ========== CEK KONDISI BAHAYA ==========
  if (gasDetected) {
    Serial.println("⚠️  GAS BERBAHAYA TERDETEKSI!");
  }
  
  if (tempDetected) {
    Serial.println("🌡️  SUHU TINGGI TERDETEKSI! (Buzzer Aktif)");
  }

  // ========== UPDATE DISPLAY ==========
  updateInfoDisplay(suhu, kelembapan, nilaigas); // Update tampilan info dengan data sensor

  // ========== SISTEM DETEKSI API ==========
  if (!flameDetected) {                        // Jika api belum terdeteksi
    // Sweep servo dan cari api
    flameDetected = scanAndDetect();           // Scan area dan deteksi api
  } else {
    // Api sudah terdeteksi, cek apakah kondisi API + GAS terpenuhi untuk pemadam
    if (checkFireGasConditionsForSuppression()) {  // Cek kondisi api + gas
      if (!fireSuppressionActive) {
        Serial.println("🚨 KONDISI API + GAS TERPENUHI - AKTIVASI SISTEM PEMADAM!");
        activateFireSuppression();             // Aktifkan sistem pemadam
      }
      
      // Lakukan penyemprotan dengan sweeping
      if (performSweepingExtinguish()) {       
        // Cek apakah api masih terdeteksi
        if (!isFlameStillDetected()) {         
          Serial.println("✅ Api berhasil dipadamkan!");
          deactivateFireSuppression();         // Matikan sistem pemadam
          flameDetected = false;               // Reset status deteksi api
          targetingServo.write(90);            // Kembalikan servo ke posisi tengah
        } else {
          Serial.println("🔄 Api masih ada, lanjut penyemprotan...");
        }
      }
    } else {
      // Api terdeteksi tapi gas belum berbahaya
      Serial.println("⚠️  Api terdeteksi, menunggu gas berbahaya untuk aktivasi relay...");
      // Tetap pantau tapi jangan aktifkan pemadam
      if (!isFlameStillDetected()) {
        flameDetected = false;                 // Reset jika api hilang
        targetingServo.write(90);              // Kembalikan servo ke posisi tengah
      }
    }
  }

  delay(200);                                  // Delay sebelum iterasi berikutnya
}

// ========== FUNGSI CEK KONDISI API + GAS ==========
bool checkFireGasConditionsForSuppression() {
  bool fireGasConditionsMet = flameDetected && gasDetected;
  
  Serial.print("Kondisi - Api: ");
  Serial.print(flameDetected ? "✓" : "✗");
  Serial.print(" | Gas: ");  
  Serial.print(gasDetected ? "✓" : "✗");
  Serial.print(" | Suhu: ");
  Serial.print(tempDetected ? "TINGGI" : "NORMAL");
  Serial.print(" | Buzzer: ");
  Serial.print(buzzerActive ? "AKTIF" : "OFF");
  Serial.print(" | Relay: ");
  Serial.println(fireGasConditionsMet ? "AKTIF" : "STANDBY");
  
  return fireGasConditionsMet;
}

// ========== FUNGSI AKTIVASI SISTEM PEMADAM ==========
void activateFireSuppression() {
  digitalWrite(relayPin, HIGH);                 // Aktifkan relay (LOW = ON)
  fireSuppressionActive = true;                // Set status pemadam aktif
  Serial.println("🚨 SISTEM PEMADAM (RELAY) DIAKTIFKAN!");
}

// ========== FUNGSI DEAKTIVASI SISTEM PEMADAM ==========
void deactivateFireSuppression() {
  digitalWrite(relayPin, LOW);                // Matikan relay (HIGH = OFF)
  fireSuppressionActive = false;               // Set status pemadam tidak aktif
  Serial.println("✅ SISTEM PEMADAM (RELAY) DINONAKTIFKAN");
}

bool scanAndDetect() {
  // Sweep dari 0 ke 180
  for (int angle = sweepStartAngle; angle <= sweepEndAngle; angle += sweepStep) {
    scanningServo.write(angle);                
    lastScanAngle = angle;                     
    delay(sweepDelay);                         

    int flame = checkFlameAtAngle(angle);      
    if (flame >= 0) {                          
      return true;                             // Kembalikan true (api terdeteksi)
    }
  }

  // Sweep balik dari 180 ke 0
  for (int angle = sweepEndAngle; angle >= sweepStartAngle; angle -= sweepStep) {
    scanningServo.write(angle);                
    lastScanAngle = angle;                     
    delay(sweepDelay);                         

    int flame = checkFlameAtAngle(angle);      
    if (flame >= 0) {                          
      return true;                             // Kembalikan true (api terdeteksi)
    }
  }

  return false;                                // Tidak ada api terdeteksi
}

int checkFlameAtAngle(int angle) {
  for (int i = 0; i < 5; i++) {                
    if (digitalRead(flameSensorPins[i]) == HIGH) { 
      int targetAngle = constrain(angle + sensorOffsets[i], 0, 180); 
      targetingServo.write(targetAngle);       
      Serial.printf("🔥 Api terdeteksi sensor %d di sudut %d → target %d\n", i, angle, targetAngle);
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

bool performSweepingExtinguish() {
  static unsigned long lastSweepTime = 0;      
  static bool sweepComplete = false;           
  static int currentExtinguishAngle = 0;       
  static bool sweepDirection = true;           
  
  if (sweepComplete) {                         
    sweepComplete = false;                     
    return true;                               
  }
  
  if (millis() - lastSweepTime < 100) {        
    return false;                              
  }
  lastSweepTime = millis();                    
  
  if (sweepDirection) {                        
    currentExtinguishAngle += 25;              
    if (currentExtinguishAngle >= 180) {       
      currentExtinguishAngle = 180;            
      sweepDirection = false;                  
    }
  } else {                                     
    currentExtinguishAngle -= 25;              
    if (currentExtinguishAngle <= 0) {         
      currentExtinguishAngle = 0;              
      sweepDirection = true;                   
      sweepComplete = true;                    
    }
  }
  
  targetingServo.write(currentExtinguishAngle); 
  Serial.printf("🧯 Penyemprotan di sudut: %d\n", currentExtinguishAngle);
  
  return sweepComplete;                        
}

// ========== UPDATE DISPLAY INFO ==========
void updateInfoDisplay(float suhu, float kelembapan, int nilaigas) {
  infoDisplay.clearDisplay();                  
  infoDisplay.setTextSize(1);                  
  infoDisplay.setTextColor(SSD1306_WHITE);     
  infoDisplay.setCursor(0, 0);                 
  
  infoDisplay.println("=== SENSOR STATUS ===");
  infoDisplay.println();                       
  
  // Temperature dengan status buzzer
  infoDisplay.print("Suhu: ");                 
  infoDisplay.print(suhu);                     
  infoDisplay.print("C ");
  if (tempDetected) {
    infoDisplay.println("[TINGGI-BZR]");
  } else {
    infoDisplay.println("[NORMAL]");
  }
  
  // Humidity
  infoDisplay.print("RH: ");                   
  infoDisplay.print(kelembapan);               
  infoDisplay.println("%");                   
  
  // Gas dengan status (trigger untuk relay)
  infoDisplay.print("Gas: ");                  
  infoDisplay.print(nilaigas);                 
  infoDisplay.print(" ");
  infoDisplay.println(gasDetected ? "[BAHAYA]" : "[OK]");
  
  // Status keseluruhan
  infoDisplay.println();                       
  infoDisplay.print("Api: ");
  infoDisplay.println(flameDetected ? "TERDETEKSI" : "TIDAK ADA");
  
  // Status Buzzer
  infoDisplay.print("Buzzer: ");
  infoDisplay.println(buzzerActive ? "AKTIF" : "OFF");
  
  // Status Relay
  infoDisplay.print("Relay: ");               
  if (fireSuppressionActive) {
    infoDisplay.println("AKTIF!");
  } else if (flameDetected && gasDetected) {
    infoDisplay.println("SIAP AKTIF");
  } else {
    infoDisplay.println("STANDBY");
  }
  
  infoDisplay.display();                       
}