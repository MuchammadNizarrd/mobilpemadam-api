#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

// ========================
// Konfigurasi Pin
// ========================
#define SDA_PIN 14
#define SCL_PIN 12
#define DHTPIN  13
#define DHTTYPE DHT22

// ========================
// Inisialisasi DHT dan OLED
// ========================
DHT dht(DHTPIN, DHTTYPE);
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1  // Reset tidak digunakan
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

void setup() {
  Serial.begin(9600);

  // Inisialisasi I2C dengan pin khusus
  Wire.begin(SDA_PIN, SCL_PIN);

  // Inisialisasi DHT22
  dht.begin();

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
}

void loop() {
  float suhu = dht.readTemperature();
  float kelembapan = dht.readHumidity();

  if (isnan(suhu) || isnan(kelembapan)) {
    Serial.println("Gagal membaca DHT22");
    display.clearDisplay();
    display.setCursor(0, 0);
    display.println("Gagal membaca sensor");
    display.display();
    delay(2000);
    return;
  }

  // Tampilkan ke Serial
  Serial.print("Suhu: ");
  Serial.print(suhu);
  Serial.print(" °C | Kelembapan: ");
  Serial.print(kelembapan);
  Serial.println(" %");

  // Tampilkan ke OLED
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println("Sensor DHT22");
  display.print("Suhu: ");
  display.print(suhu);
  display.println(" C");
  display.print("Lembab: ");
  display.print(kelembapan);
  display.println(" %");
  display.display();

  delay(2000);
}
 