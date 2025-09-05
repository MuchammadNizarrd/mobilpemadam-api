//setup include
#include <ESP32Servo.h>      // Library untuk mengontrol servo motor dengan ESP32
#include <Wire.h>            // Library untuk komunikasi I2C
#include <Adafruit_GFX.h>    // Library untuk grafik display OLED
#include <Adafruit_SSD1306.h> // Library untuk kontrol display OLED SSD1306
#include <DHT.h>             // Library untuk sensor suhu dan kelembapan DHT
#include "all_frames.h"      // File berisi frame animasi untuk display emote
#include "sleep.h"           // File berisi frame animasi untuk mode sleep/tidur

//define pins dht
#define DHTPIN  13           // Pin GPIO yang terhubung ke sensor DHT
#define DHTTYPE DHT22        // Tipe sensor DHT yang digunakan (DHT22/AM2302)

// GPIO pins for the 5 flame sensors
int flameSensorPins[5] = {21, 19, 18, 17, 16}; // Array pin untuk 5 sensor api

// GPIO pins for the two servo motors
int scanningServoPin = 22;   // Servo yang melakukan gerakan scanning/sweeping
int targetingServoPin = 23;  // Servo yang menunjuk ke arah api terdeteksi

// Relay, buzzer dan mq2
int relayPin = 34;            // Pin kontrol relay untuk sistem pemadam
int mq2Pin = 4;              // Pin analog untuk sensor gas MQ-2
int buzzerPin = 15;          // Pin digital untuk buzzer (alarm)

//for oled 1
#define SDA_PIN 12          // Pin SDA untuk I2C OLED pertama (display emote)
#define SCL_PIN 14           // Pin SCL untuk I2C OLED pertama (display emote)

//for oled 2
#define SDA_PIN2 27          // Pin SDA untuk I2C OLED kedua (display informasi)
#define SCL_PIN2 26          // Pin SCL untuk I2C OLED kedua (display informasi)

// ========== THRESHOLD SETTINGS ==========
const int gasThreshold = 1000;      // Nilai batas deteksi gas (ambang bahaya)
const float tempThreshold = 35.0;   // Nilai batas deteksi suhu dalam Celsius
// ========================================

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
bool tempDetected = false;        // Status deteksi suhu tinggi
bool fireSuppressionActive = false; // Status sistem pemadam aktif
// =====================================


//oled settings(mata racing)
#define SCREEN_WIDTH 128     // Lebar layar OLED dalam piksel
#define SCREEN_HEIGHT 64     // Tinggi layar OLED dalam piksel
#define OLED_RESET -1        // Reset tidak digunakan (-1)

//Display addresses - both can use the same address (0x3C) because they're on different I2C buses
#define OLED_ADDRESS 0x3C    // Alamat I2C untuk kedua display OLED

//DELAY FOR EMOTE
#define FRAME_DELAY 24       // Delay antar frame animasi (~24FPS)

// Create two I2C interfaces
TwoWire I2Cone = TwoWire(0); // Antarmuka I2C pertama (bus 0)
TwoWire I2Ctwo = TwoWire(1); // Antarmuka I2C kedua (bus 1)

// Create two display objects
Adafruit_SSD1306 emoteDisplay(SCREEN_WIDTH, SCREEN_HEIGHT, &I2Cone, OLED_RESET); // Display untuk animasi ekspresi
Adafruit_SSD1306 infoDisplay(SCREEN_WIDTH, SCREEN_HEIGHT, &I2Ctwo, OLED_RESET);  // Display untuk informasi sensor

void setup() {
  Serial.begin(115200);      // Inisialisasi komunikasi serial dengan baud rate 115200

  // Initialize both I2C buses with their respective pins
  I2Cone.begin(SDA_PIN, SCL_PIN);    // Mulai I2C bus pertama dengan pin yang ditentukan
  I2Ctwo.begin(SDA_PIN2, SCL_PIN2);  // Mulai I2C bus kedua dengan pin yang ditentukan
  Serial.println("Starting Enhanced Fire Suppression System..."); // Pesan inisialisasi

  // Initialize emote OLED display on first I2C bus
  if (!emoteDisplay.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) { // Inisialisasi display emote
    Serial.println(F("Emote OLED display initialization failed")); // Pesan error jika gagal
    while (true);  // Berhenti program jika display gagal diinisialisasi
  }
  
  // Initialize info OLED display on second I2C bus
  if (!infoDisplay.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) { // Inisialisasi display info
    Serial.println(F("Info OLED display initialization failed")); // Pesan error jika gagal
    while (true);  // Berhenti program jika display gagal diinisialisasi
  }

  // inisialisasi display untuk oled 1 dan 2
  emoteDisplay.clearDisplay();                 // Bersihkan display emote
  emoteDisplay.setTextSize(1);                 // Set ukuran teks ke 1
  emoteDisplay.setTextColor(SSD1306_WHITE);    // Set warna teks ke putih
  emoteDisplay.setCursor(0, 0);                // Set posisi kursor ke (0,0)
  emoteDisplay.println("Emote Display");       // Tulis teks ke buffer display
  emoteDisplay.println("Initializing...");     // Tulis teks ke buffer display
  emoteDisplay.println("SISTEM PEMADAM");      // Tulis teks ke buffer display
  emoteDisplay.println("API CANGGIH");         // Tulis teks ke buffer display
  emoteDisplay.display();                      // Tampilkan buffer ke layar
  
  infoDisplay.clearDisplay();                  // Bersihkan display info
  infoDisplay.setTextSize(1);                  // Set ukuran teks ke 1
  infoDisplay.setTextColor(SSD1306_WHITE);     // Set warna teks ke putih
  infoDisplay.setCursor(0, 0);                 // Set posisi kursor ke (0,0)
  infoDisplay.println("MONITOR SENSOR");       // Tulis teks ke buffer display
  infoDisplay.println("BY TIM NAGA");          // Tulis teks ke buffer display
  infoDisplay.println("TRIPLE DETECTION");     // Tulis teks ke buffer display
  infoDisplay.println("SYSTEM READY");         // Tulis teks ke buffer display
  infoDisplay.display();                       // Tampilkan buffer ke layar
  
  delay(2000);                                 // Delay 2 detik agar pesan dapat dibaca

  // Inisialisasi DHT22
  dht.begin();                                 // Memulai komunikasi dengan sensor DHT

  // Setup relay
  pinMode(relayPin, OUTPUT);                   // Set pin relay sebagai output
  digitalWrite(relayPin, HIGH);                // OFF (karena relay aktif LOW)

  //setup mq2 dan buzzer
  pinMode(buzzerPin, OUTPUT);                
  Serial.println("Sistem Deteksi Multi-Parameter"); // Pesan inisialisasi sistem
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
    fireTruckSiren();                          // Sirine gas
  }
  
  if (tempDetected) {
    Serial.println("🌡️  SUHU TINGGI TERDETEKSI!");
  }

  // ========== UPDATE DISPLAY ==========
  updateEmoteDisplay(nilaigas);                // Update tampilan emote berdasarkan kondisi
  updateInfoDisplay(suhu, kelembapan, nilaigas); // Update tampilan info dengan data sensor

  // ========== SISTEM DETEKSI API ==========
  if (!flameDetected) {                        // Jika api belum terdeteksi
    // Sweep servo dan cari api
    flameDetected = scanAndDetect();           // Scan area dan deteksi api
  } else {
    // Api sudah terdeteksi, cek apakah semua kondisi terpenuhi untuk pemadam
    if (checkAllConditionsForSuppression()) {  // Cek semua kondisi (api + gas + suhu)
      if (!fireSuppressionActive) {
        Serial.println("🚨 SEMUA KONDISI TERPENUHI - AKTIVASI SISTEM PEMADAM!");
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
      // Api terdeteksi tapi kondisi lain belum terpenuhi
      Serial.println("⚠️  Api terdeteksi, menunggu kondisi gas dan suhu...");
      // Tetap pantau tapi jangan aktifkan pemadam
      if (!isFlameStillDetected()) {
        flameDetected = false;                 // Reset jika api hilang
        targetingServo.write(90);              // Kembalikan servo ke posisi tengah
      }
    }
  }

  delay(200);                                  // Delay sebelum iterasi berikutnya
}

// ========== FUNGSI CEK SEMUA KONDISI ==========
bool checkAllConditionsForSuppression() {
  bool allConditionsMet = flameDetected && gasDetected && tempDetected;
  
  Serial.print("Kondisi - Api: ");
  Serial.print(flameDetected ? "✓" : "✗");
  Serial.print(" | Gas: ");  
  Serial.print(gasDetected ? "✓" : "✗");
  Serial.print(" | Suhu: ");
  Serial.print(tempDetected ? "✓" : "✗");
  Serial.print(" | Pemadam: ");
  Serial.println(allConditionsMet ? "AKTIF" : "STANDBY");
  
  return allConditionsMet;
}

// ========== FUNGSI AKTIVASI SISTEM PEMADAM ==========
void activateFireSuppression() {
  digitalWrite(relayPin, LOW);                 // Aktifkan relay (LOW = ON)
  fireSuppressionActive = true;                // Set status pemadam aktif
  Serial.println("🚨 SISTEM PEMADAM DIAKTIFKAN!");
  kebakaran();                                 // Sirine kebakaran
}

// ========== FUNGSI DEAKTIVASI SISTEM PEMADAM ==========
void deactivateFireSuppression() {
  digitalWrite(relayPin, HIGH);                // Matikan relay (HIGH = OFF)
  fireSuppressionActive = false;               // Set status pemadam tidak aktif
  noTone(buzzerPin);                          // Matikan sirine
  Serial.println("✅ SISTEM PEMADAM DINONAKTIFKAN");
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

// ========== SIRINE GAS ==========
void fireTruckSiren() {
  // Naik perlahan dari 400 Hz ke 1200 Hz
  for (int freq = 400; freq <= 1200; freq += 10) { 
    tone(buzzerPin, freq);                     
    delay(2);                                  
  }

  // Turun perlahan dari 1200 Hz ke 400 Hz
  for (int freq = 1200; freq >= 400; freq -= 10) { 
    tone(buzzerPin, freq);                     
    delay(2);                                  
  }
}

// ========== SIRINE KEBAKARAN ==========
void kebakaran(){
  // Nada naik cepat
  for (int freq = 500; freq <= 2000; freq += 15) { 
    tone(buzzerPin, freq);                     
    delay(1);                                  
  }

  // Nada turun cepat
  for (int freq = 2000; freq >= 500; freq -= 15) { 
    tone(buzzerPin, freq);                     
    delay(1);                                  
  }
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

// ========== UPDATE DISPLAY EMOTE ==========
void updateEmoteDisplay(int nilaigas){
  static unsigned long lastFrameTime = 0;      
  static int currentFrame = 0;                 
  static int currentSleepFrame = 0;            
  unsigned long currentTime = millis();        
  
  // Tampilkan animasi berdasarkan kondisi bahaya
  if (flameDetected && gasDetected && tempDetected) {
    // Semua kondisi bahaya terpenuhi - animasi darurat
    if (currentTime - lastFrameTime >= FRAME_DELAY/2) { // Animasi lebih cepat
      lastFrameTime = currentTime;             
      emoteDisplay.clearDisplay();             
      emoteDisplay.drawBitmap(0, 0, sleepFrames[currentSleepFrame], SLEEP_FRAME_WIDTH, SLEEP_FRAME_HEIGHT, SSD1306_WHITE);
      emoteDisplay.display();                  
      currentSleepFrame = (currentSleepFrame + 1) % SLEEP_TOTAL_FRAMES;
    }
  } else if (gasDetected || tempDetected || flameDetected) {
    // Ada kondisi bahaya tapi belum lengkap
    if (currentTime - lastFrameTime >= FRAME_DELAY) { 
      lastFrameTime = currentTime;             
      emoteDisplay.clearDisplay();             
      emoteDisplay.drawBitmap(0, 0, sleepFrames[currentSleepFrame], SLEEP_FRAME_WIDTH, SLEEP_FRAME_HEIGHT, SSD1306_WHITE);
      emoteDisplay.display();                  
      currentSleepFrame = (currentSleepFrame + 1) % SLEEP_TOTAL_FRAMES;
    }
  } else {                                     
    // Kondisi normal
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

// ========== UPDATE DISPLAY INFO ==========
void updateInfoDisplay(float suhu, float kelembapan, int nilaigas) {
  infoDisplay.clearDisplay();                  
  infoDisplay.setTextSize(1);                  
  infoDisplay.setTextColor(SSD1306_WHITE);     
  infoDisplay.setCursor(0, 0);                 
  
  infoDisplay.println("=== SENSOR STATUS ===");
  infoDisplay.println();                       
  
  // Temperature dengan status
  infoDisplay.print("Suhu: ");                 
  infoDisplay.print(suhu);                     
  infoDisplay.print("C ");
  infoDisplay.println(tempDetected ? "[TINGGI]" : "[OK]");
  
  // Humidity
  infoDisplay.print("RH: ");                   
  infoDisplay.print(kelembapan);               
  infoDisplay.println("%");                   
  
  // Gas dengan status
  infoDisplay.print("Gas: ");                  
  infoDisplay.print(nilaigas);                 
  infoDisplay.print(" ");
  infoDisplay.println(gasDetected ? "[BAHAYA]" : "[OK]");
  
  // Status keseluruhan
  infoDisplay.println();                       
  infoDisplay.print("Api: ");
  infoDisplay.println(flameDetected ? "TERDETEKSI" : "TIDAK ADA");
  
  infoDisplay.print("Pemadam: ");               
  if (fireSuppressionActive) {
    infoDisplay.println("AKTIF!");
  } else if (flameDetected || gasDetected || tempDetected) {
    infoDisplay.println("STANDBY");
  } else {
    infoDisplay.println("NORMAL");
  }
  
  infoDisplay.display();                       
}