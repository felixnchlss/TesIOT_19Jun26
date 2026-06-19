#include <Arduino.h>
#include <WiFi.h>
#include "time.h"
#include <Wire.h>
#include <Adafruit_PN532.h>
#include <ESP32Encoder.h> // Library hardware encoder khusus ESP3

#include "device.h"
#include "firebase.h"

// --- Konfigurasi WiFi & Waktu ---
// const char* ssid = "Itel S23"; 
// const char* password = "snapnaga8gen2";
const char* ssid = "CEIOT";
const char* password = "CE-1OT@!";
const char* ntpServer  = "pool.ntp.org";
const long  gmtOffset_sec = 7 * 3600; 
const int   daylightOffset_sec = 0;

TFT_eSPI tft = TFT_eSPI(); 
Adafruit_PN532 nfc(PN532_IRQ, PN532_RESET);
ESP32Encoder encoder; // Objek encoder global hardware

AppState currentState = IDLE;

// Penyimpanan sementara (Cache)
String tempNIM = "";
String tempName = "";
String tempBarcode = "";
String tempItemName = "";

const int JUMLAH_MENU = 6;
String menuItems[JUMLAH_MENU] = {
  "1. Prototyping & Development", "2. Educational Workshops",
  "3. Research & Experimentation", "4. Learning & Discussion",
  "5. Collaborative Projects", "6. Other"
};

volatile int indexMenu = 0;
int prevIndexMenu = -1;
int detikTerakhir = -1; 

String scanBuffer = "";
const unsigned long SCANNER_TIMEOUT = 200;  
unsigned long lastReadTime = 0;

unsigned long lastRFIDCheck = 0;
const unsigned long INTERVAL_RFID = 150; 

String getTimeStr() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) return "--:--";
  char buffer[6];
  strftime(buffer, sizeof(buffer), "%H:%M", &timeinfo);
  return String(buffer);
}

String getDateStr() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) return "";
  char buffer[11];
  strftime(buffer, sizeof(buffer), "%Y-%m-%d", &timeinfo);
  return String(buffer);
}

void tampilkanJam() {
  if (currentState != IDLE) return; 
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) return; 
  
  if (timeinfo.tm_sec != detikTerakhir) {
    char bufferJam[10];
    strftime(bufferJam, sizeof(bufferJam), "%H:%M:%S", &timeinfo);
    
    tft.setTextFont(4);
    tft.setTextDatum(TR_DATUM); 
    tft.setTextColor(TFT_WHITE, TFT_BLACK); 
    tft.drawString(bufferJam, tft.width() - 10, 10);
    detikTerakhir = timeinfo.tm_sec;
  }
}

void drawMessageScreen(String line1, String line2, String line3, uint16_t bgColor, uint16_t textColor) {
  tft.fillScreen(bgColor);
  tft.setTextFont(4);
  tft.setTextColor(textColor, bgColor);
  tft.setTextDatum(MC_DATUM);
  if (line1 != "") tft.drawString(line1, tft.width()/2, tft.height()/2 - 30);
  if (line2 != "") tft.drawString(line2, tft.width()/2, tft.height()/2);
  if (line3 != "") tft.drawString(line3, tft.width()/2, tft.height()/2 + 30);
}

void drawIdleScreen() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextFont(4);
  tft.setTextDatum(MC_DATUM);
  
  // Baris 1: Teks InventorIt (Warna Hijau/Cyan opsional, di sini memakai Kuning agar kontras)
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString("InventorIt", tft.width()/2, tft.height()/2 - 50);
  
  // Baris 2: Welcome to Lab!
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawString("Welcome to Lab!", tft.width()/2, tft.height()/2 - 15);
  
  // Baris 3: Please scan card
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("Please scan card", tft.width()/2, tft.height()/2 + 20);
  
  // Baris 4: to check in
  tft.drawString("to check in", tft.width()/2, tft.height()/2 + 50);
  
  detikTerakhir = -1; 
  currentState = IDLE;
}

void drawPurposeMenu(bool fullRender = false) {
  int currentSelection = indexMenu;
  int xTeks = 20;
  int yAwal = 110;
  int jarakY = 32;
  int xCentang = tft.width() - 20; // Posisi X ujung kanan untuk centang

  // 1. KONDISI AWAL / FULL RENDER: Gambar judul dan list teks menu (Hanya sekali saja)
  if (fullRender || prevIndexMenu == -1) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextFont(4);
    tft.setTextDatum(TC_DATUM);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);

    String firstName = tempName;
    int firstSpace = tempName.indexOf(' '); 
    if (firstSpace != -1) {
      firstName = tempName.substring(0, firstSpace); 
    }

    tft.drawString("Hello, " + firstName + " (" + tempNIM + ") !", tft.width()/2, 10);
    
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("Checked in jam " + getTimeStr(), tft.width()/2, 40);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString("Pilih purpose:", tft.width()/2, 70);
    tft.drawLine(10, 100, tft.width() - 10, 100, TFT_DARKGREY);

    // Menggambar semua teks menu statis dari 1-6 dengan warna putih biasa
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    for (int i = 0; i < JUMLAH_MENU; i++) {
      int yTeks = yAwal + (i * jarakY) + 15;
      tft.drawString(menuItems[i], xTeks, yTeks);
    }
    
    // Gambar centang awal di posisi indeks saat ini
    int yTeksAwal = yAwal + (currentSelection * jarakY) + 15;
    tft.setTextDatum(MR_DATUM);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString("[ V ]", xCentang, yTeksAwal);
    
    prevIndexMenu = currentSelection;
    return; // Keluar fungsi karena render awal selesai
  }

  // 2. KONDISI BERPUTAR (PARTIAL REFRESH): Hanya hapus & gambar ulang centang saja!
  if (prevIndexMenu != currentSelection) {
    tft.setTextFont(4);
    
    // A. Hapus centang lama di baris sebelumnya
    int yKotakLama = yAwal + (prevIndexMenu * jarakY);
    // Membuat kotak hitam kecil khusus di ujung kanan (lebar 60px cukup untuk menghapus "[ V ]")
    tft.fillRect(tft.width() - 70, yKotakLama, 60, 30, TFT_BLACK);

    // B. Gambar centang baru di baris yang baru dipilih
    int yTeksBaru = yAwal + (currentSelection * jarakY) + 15;
    tft.setTextDatum(MR_DATUM);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString("[ V ]", xCentang, yTeksBaru);

    // Perbarui state posisi terakhir
    prevIndexMenu = currentSelection;
  }
}

void handleRFID(String uid) {
  drawMessageScreen("", "Memeriksa DB...", "", TFT_ORANGE, TFT_BLACK);

  String nim = FB_GetNIM(uid);
  if (nim == "") {
    drawMessageScreen("Access Denied", "Kartu Tidak Terdaftar", "UID: " + uid, TFT_RED, TFT_WHITE);
    delay(3000); drawIdleScreen(); return;
  }

  String name; bool isCheckedIn;
  if (!FB_GetStudent(nim, name, isCheckedIn)) {
    drawMessageScreen("Error", "Gagal Akses Data User", "", TFT_RED, TFT_WHITE);
    delay(2000); drawIdleScreen(); return;
  }

  if (currentState == IDLE) {
    if (isCheckedIn) {
      FB_SetAttendance(nim, false, 0, ""); 
      drawMessageScreen(name + " (" + nim + ")", "check out jam " + getTimeStr() + ".", "Sampai jumpa!", TFT_DARKGREEN, TFT_WHITE);
      delay(3000);
      drawIdleScreen();
    } else {
      tempNIM = nim;
      tempName = name;
      currentState = SELECT_PURPOSE;
      indexMenu = 0;
      prevIndexMenu = -1;
      encoder.setCount(0); // Reset hardware counter ke posisi awal
      drawPurposeMenu(true);
    }
  } 
  else if (currentState == WAIT_CARD_BORROW) {
    FB_BorrowItem(tempBarcode, tempItemName, nim, name);
    drawMessageScreen(name + " (" + nim + ")", "sukses meminjam alat.", "", TFT_PURPLE, TFT_WHITE);
    delay(3500);
    drawIdleScreen();
  }
}

void handleBarcode(String barcode) {
  if (currentState != IDLE) return; 
  
  Serial.print("\n>> Barcode Terbaca dari Scanner: ");
  Serial.println(barcode);
  
  drawMessageScreen("", "Mencari Barang...", "", TFT_ORANGE, TFT_BLACK);

  String itemStatus = "";
  String borrowerID = "";
  String borrowerName = "";
  
  String itemName = FB_GetItem(barcode, itemStatus, borrowerID, borrowerName);

  if (itemName == "") {
    drawMessageScreen("Error", "Koneksi DB Gagal", "", TFT_RED, TFT_WHITE);
    delay(2000); drawIdleScreen(); return;
  }

  if (itemStatus == "unavailable") {
    drawMessageScreen("Maaf", "Barang Tidak Tersedia", "(Rusak/Maintenance)", TFT_RED, TFT_WHITE);
    delay(3000); drawIdleScreen(); return;
  } 
  else if (itemStatus == "borrowed") {
    FB_ReturnItem(barcode, itemName, borrowerID, borrowerName);
    
    String txtName = borrowerName != "" ? borrowerName : "User";
    drawMessageScreen(txtName, "sukses return barang:", itemName, TFT_DARKGREEN, TFT_WHITE);
    delay(3000);
    drawIdleScreen();
  } 
  else {
    tempBarcode = barcode;
    tempItemName = itemName;
    currentState = WAIT_CARD_BORROW;
    drawMessageScreen(itemName, "silakan scan kartu", "untuk meminjam alat", TFT_BLUE, TFT_WHITE);
  }
}

void setup() {
  Serial.begin(115200);

  tft.init();
  encoder.attachSingleEdge(PIN_ENCODER_A, PIN_ENCODER_B);
  tft.setRotation(3); // Ubah ke 3 jika posisi layar fisik terbalik
  drawMessageScreen("", "Connecting WiFi...", "", TFT_BLACK, TFT_WHITE);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(500); }
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  
  Firebase_Init();

  nfc.begin();
  if (nfc.getFirmwareVersion()) nfc.SAMConfig(); 

  // --- WAJIB TAMBAHKAN KEMBALI 2 BARIS INI ---
  pinMode(PIN_ENCODER_A, INPUT_PULLUP);
  pinMode(PIN_ENCODER_B, INPUT_PULLUP);
  // ------------------------------------------
  
  pinMode(PIN_TOMBOL, INPUT_PULLUP);

  // Hubungkan ke hardware counter setelah pin dipastikan mendapat Pull-Up
  encoder.attachHalfQuad(PIN_ENCODER_A, PIN_ENCODER_B);
  encoder.setCount(0); 

  Serial2.begin(SCANNER_BAUD, SERIAL_8N1, RX2_PIN, TX2_PIN);
  delay(500);
  
  drawIdleScreen();
}

void loop() {
  tampilkanJam();

if (currentState == SELECT_PURPOSE) {
    // Variable statis untuk menyimpan waktu terakhir menu digeser
    static unsigned long lastEncoderMoveTime = 0;
    unsigned long currentMillis = millis();

    // Membaca pergeseran pulsa dari hardware encoder
    long newCount = encoder.getCount();
    
    // DELAY DEBOUNCE: Hanya respon jika sudah melewati 150 ms dari geseran terakhir
    // Kamu bisa menaikkan angka 150 ke 200 atau 250 jika dirasa masih kurang lambat
    if (abs(newCount) >= 1 && (currentMillis - lastEncoderMoveTime >= 150)) { 
      
      if (newCount < 0) { 
        indexMenu++; // Clockwise -> Ke bawah
        if (indexMenu >= JUMLAH_MENU) indexMenu = 0;
      } else {
        indexMenu--; // Counter-Clockwise -> Ke atas
        if (indexMenu < 0) indexMenu = JUMLAH_MENU - 1;
      }
      
      encoder.setCount(0); // Reset hardware counter ke nol
      lastEncoderMoveTime = currentMillis; // Update waktu pergeseran terakhir
    } else if (currentMillis - lastEncoderMoveTime < 150) {
      // Jika diputar terlalu cepat sebelum 150ms, abaikan sisa pulsanya agar tidak menumpuk
      encoder.setCount(0); 
    }

    if (prevIndexMenu != indexMenu) {
      drawPurposeMenu(false);
    }

    if (digitalRead(PIN_TOMBOL) == LOW) {
      delay(50); 
      if (digitalRead(PIN_TOMBOL) == LOW) { 
        drawMessageScreen("", "Menyimpan ke DB...", "", TFT_ORANGE, TFT_BLACK);
        
        int selectedPurpose = indexMenu + 1; 
        String tanggalHariIni = getDateStr(); 
        
        FB_SetAttendance(tempNIM, true, selectedPurpose, tanggalHariIni);
        
        drawMessageScreen("Sukses!", "Data Tersimpan", "", TFT_DARKGREEN, TFT_WHITE);
        delay(2000); 
        drawIdleScreen(); 
        while(digitalRead(PIN_TOMBOL) == LOW); 
      }
    }
  }

  if ((currentState == IDLE || currentState == WAIT_CARD_BORROW) && (millis() - lastRFIDCheck >= INTERVAL_RFID)) {
    lastRFIDCheck = millis(); 
    uint8_t uid[] = { 0, 0, 0, 0, 0, 0, 0 };  
    uint8_t uidLength;                        

    if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 30)) {
      String parsedUidStr = "";
      for (uint8_t i = 0; i < uidLength; i++) {
        if (uid[i] < 0x10) parsedUidStr += "0"; 
        parsedUidStr += String(uid[i], HEX);
      }
      parsedUidStr.toUpperCase(); 
      handleRFID(parsedUidStr);
    }
  }

  if (currentState == IDLE) {
    while (Serial2.available()) {
      char incomingByte = Serial2.read();
      scanBuffer += incomingByte;
      lastReadTime = millis();
      
      if (incomingByte == '\n' || incomingByte == '\r') {
        scanBuffer.trim();
        if (scanBuffer.length() > 0) handleBarcode(scanBuffer); 
        scanBuffer = ""; 
      }
    } 
    
    if (scanBuffer.length() > 0 && (millis() - lastReadTime > SCANNER_TIMEOUT)) {
      scanBuffer.trim();
      if (scanBuffer.length() > 0) handleBarcode(scanBuffer);
      scanBuffer = "";
    }
  }
}