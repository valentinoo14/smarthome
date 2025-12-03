#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <time.h>

// Wi-Fi credentials
const char* ssid = "LikeTheWind";    // nama Wi-Fi anda (SSID)
const char* password = "12121212";  // password Wi-Fi anda

// Firebase credentials
#define API_KEY "AIzaSyC64375TGUApC-wICt8IGOEfikTTo9XQi0"    // Found in Project Settings > General
#define DATABASE_URL "https://post-test-11-default-rtdb.asia-southeast1.firebasedatabase.app/"  // From Realtime Database URL
#define USER_EMAIL "valentino@gmail.com"  // email user saat membuat database
#define USER_PASSWORD "valent12345"    // password user yang telah didaftarkan

// Pin definitions
#define LDR_PIN 19
#define SOIL_PIN 18
#define PIR_PIN 17
#define FLAME_PIN 16
#define OBJECT_PIN 15
#define DHT_PIN 23

// NTP Configuration
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 7 * 3600; // WIB (UTC+7)
const int daylightOffset_sec = 0;

// Variables
int lightLevel = 0;
int soilPercent = 0;
bool motionDetected = false;
bool flameDetected = false;
bool objectDetected = false;

// Timing variables
unsigned long lastSensorUpdate = 0;
const unsigned long sensorInterval = 5000; // 5 detik

// Firebase objects
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// ============ DEKLARASI FUNGSI ============
void connectWiFi();
void tokenStatusCallback(TokenInfo info);
unsigned long getTimestamp();
void bacasenddata();
void bacasensorsendata();

// ============ SETUP ============
void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n== SMART PLANT GREENHOUSE ==");
  Serial.println("Initialisasi sistem...\n");
  
  // Pin modes
  pinMode(LDR_PIN, INPUT);
  pinMode(SOIL_PIN, INPUT);
  pinMode(PIR_PIN, INPUT);
  pinMode(FLAME_PIN, INPUT);
  pinMode(OBJECT_PIN, INPUT);
  pinMode(DHT_PIN, INPUT);
  
  // Connect WiFi
  connectWiFi();
  
  // Setup NTP Time
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.println("Sinkronisasi waktu dengan NTP...");
  delay(2000);
  
  // Firebase config
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;
  config.token_status_callback = tokenStatusCallback;
  
  Serial.println("Menghubungkan ke Firebase...");
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
  
  unsigned long fbStart = millis();
  while (!Firebase.ready() && millis() - fbStart < 10000) {
    Serial.print(".");
    delay(500);
  }
  
  if (Firebase.ready()) {
    Serial.println("\n✓ Firebase terhubung!");
    Serial.println("✓ Sistem siap monitoring!\n");
  } else {
    Serial.println("\n✗ Firebase gagal terhubung, sistem tetap berjalan...\n");
  }
}

// ============ LOOP ============
void loop() {
  // Cek koneksi WiFi
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi terputus! Mencoba reconnect...");
    connectWiFi();
  }
  
  // Update sensor secara berkala
  unsigned long now = millis();
  if (now - lastSensorUpdate > sensorInterval) {
    lastSensorUpdate = now;
    bacasenddata();
  }
  
  // Delay kecil untuk stabilitas
  delay(100);
}

// ============ FUNGSI KONEKSI WiFi ============
void connectWiFi() {
  WiFi.begin(ssid, password);
  Serial.print("Menghubungkan ke WiFi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
    if (millis() - start > 20000) {
      Serial.println("\n✗ Gagal terhubung WiFi - restart...");
      ESP.restart();
    }
  }
  Serial.println();
  Serial.println("✓ WiFi Terhubung!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

// ============ FUNGSI UNTUK MENDAPATKAN TIMESTAMP ============
unsigned long getTimestamp() {
  time_t now;
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("✗ Gagal mendapat waktu NTP, gunakan millis()");
    return millis();
  }
  time(&now);
  return (unsigned long)now * 1000; // Convert ke milliseconds untuk JavaScript
}

// ============ FUNGSI UNTUK MEMBACA SENSOR DAN KIRIM KE FIREBASE ============
void bacasenddata() {
  Serial.println("\n---"); 
  Serial.println("PEMBACAAN SENSOR GREENHOUSE"); 
  Serial.println(""); 
  
  // == BACA LDR (Cahaya) == 
  int rawldr = analogRead(LDR_PIN); 
  // Mapping: LDR semakin gelap = nilai ADC semakin tinggi 
  // Invert untuk mendapat presentase cahaya (0% = gelap, 100% = terang) 
  lightLevel = map(rawldr, 4005, 0, 0, 100); 
  lightLevel = constrain(lightLevel, 0, 100); 
  Serial.printf("   Cahaya: %d %% (ADC: %d)\n", lightLevel, rawldr);
  
  // == BACA SOIL MOISTURE == 
  int rawSoil = analogRead(SOIL_PIN); 
  // Mapping: Sensor kering = nilai tinggi, basah = nilai rendah 
  // Invert untuk mendapat presentase kelembaban (0% = kering, 100% = basah) 
  soilPercent = map(rawSoil, 4005, 0, 0, 100); 
  soilPercent = constrain(soilPercent, 0, 100); 
  Serial.printf("   Kelembaban Tanah: %d %% (ADC: %d)\n", soilPercent, rawSoil); 
  
  if (soilPercent < 40) {
    Serial.println("   STATUS: KERING - Perlu penyiraman!"); 
  } else { 
    Serial.println("   STATUS: Kelembaban cukup"); 
  }
  
  // === BACA SENSOR DIGITAL ===
  motionDetected = digitalRead(PIR_PIN) == HIGH;
  flameDetected = digitalRead(FLAME_PIN) == HIGH;
  objectDetected = digitalRead(OBJECT_PIN) == HIGH;
  
  Serial.printf("   Gerakan (PIR): %s\n", motionDetected ? "TERDETEKSI ▲" : "Tidak ada");
  Serial.printf("   Api: %s\n", flameDetected ? "TERDETEKSI ▲" : "Aman");
  Serial.printf("   Objek: %s\n", objectDetected ? "TERDETEKSI" : "Tidak ada");
  
  // === KIRIM KE FIREBASE ===
  if (Firebase.ready()) {
    Serial.println("\n⇨ Mengirim data ke Firebase...");
    
    String basePath = "/greenhouse/sensors";
    bool allSuccess = true;
    
    // Kirim Light Level
    if (Firebase.RTDB.setInt(&fbdo, basePath + "/lightLevel", lightLevel)) {
      Serial.println("   ✓ lightLevel terkirim");
    } else {
      Serial.printf("   ✗ lightLevel gagal: %s\n", fbdo.errorReason().c_str());
      allSuccess = false;
    }
    
    // Kirim Soil Moisture
    if (Firebase.RTDB.setInt(&fbdo, basePath + "/soilMoisture", soilPercent)) {
      Serial.println("   ✓ soilMoisture terkirim");
    } else {
      Serial.printf("   ✗ soilMoisture gagal: %s\n", fbdo.errorReason().c_str());
      allSuccess = false;
    }
    
    // Kirim Motion (PIR)
    if (Firebase.RTDB.setBool(&fbdo, basePath + "/motion", motionDetected)) {
      Serial.println("   ✓ motion terkirim");
    } else {
      Serial.printf("   ✗ motion gagal: %s\n", fbdo.errorReason().c_str());
      allSuccess = false;
    }
    
    // Kirim Flame
    if (Firebase.RTDB.setBool(&fbdo, basePath + "/flame", flameDetected)) {
      Serial.println("   ✓ flame terkirim");
    } else {
      Serial.printf("   ✗ flame gagal: %s\n", fbdo.errorReason().c_str());
      allSuccess = false;
    }
    
    // Kirim Object
    if (Firebase.RTDB.setBool(&fbdo, basePath + "/object", objectDetected)) {
      Serial.println("   ✓ object terkirim");
    } else {
      Serial.printf("   ✗ object gagal: %s\n", fbdo.errorReason().c_str());
      allSuccess = false;
    }
    
    // Kirim Timestamp (epoch milliseconds untuk JavaScript Date)
    unsigned long timestamp = getTimestamp();
    if (Firebase.RTDB.setDouble(&fbdo, basePath + "/timestamp", timestamp)) {
      Serial.printf("   ✓ timestamp terkirim (%lu)\n", timestamp);
    } else {
      Serial.printf("   ✗ timestamp gagal: %s\n", fbdo.errorReason().c_str());
      allSuccess = false;
    }
    
    if (allSuccess) {
      Serial.println("\n✅ Semua data berhasil dikirim!");
    } else {
      Serial.println("\n⚠️ Beberapa data gagal dikirim");
    }
    
  } else {
    Serial.println("\n✗ Firebase belum siap, skip pengiriman");
  }
  
  Serial.println("---\n");
}

// ============ CALLBACK FUNGSI TOKEN ============
void tokenStatusCallback(TokenInfo info) {
  switch (info.status) {
    case token_status_error:
      Serial.printf("Token error: %s\n", info.error.c_str());
      break;
    case token_status_ready:
      Serial.println("Token siap");
      break;
    case token_status_refresh:
      Serial.println("Refresh token");
      break;
  }
}