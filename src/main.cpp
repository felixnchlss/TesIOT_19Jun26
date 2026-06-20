#include <Arduino.h>
#include <WiFi.h>
#include "time.h"
#include <Wire.h>
#include <Adafruit_PN532.h>
#include <ESP32Encoder.h> // Library hardware encoder khusus ESP3

#include "device.h"
#include "firebase.h"

// --- Konfigurasi WiFi & Waktu ---
 const char* ssid = "Itel S23"; 
 const char* password = "snapnaga8gen2";
//const char* ssid = "CEIOT";
//const char* password = "CE-1OT@!";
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

// --- [BARU] Variabel untuk Timeout & Status Pinjam ---
unsigned long lastInteractionTime = 0;
const unsigned long TIMEOUT_DURATION = 25000; // 25 detik
bool isPendingBorrow = false; // Flag mengingat jika ada alat yang mau dipinjam saat dipaksa check-in
// -----------------------------------------------------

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
  
  // Baris 1: Teks InventorIt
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
  isPendingBorrow = false; // [BARU] Reset flag setiap kali kembali ke layar awal
}

void drawPurposeMenu(bool fullRender = false) {
  int currentSelection = indexMenu;
  int xTeks = 20;
  int yAwal = 110;
  int jarakY = 32;
  int xCentang = tft.width() - 20;

  // 1. KONDISI AWAL / FULL RENDER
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

    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    for (int i = 0; i < JUMLAH_MENU; i++) {
      int yTeks = yAwal + (i * jarakY) + 15;
      tft.drawString(menuItems[i], xTeks, yTeks);
    }
    
    int yTeksAwal = yAwal + (currentSelection * jarakY) + 15;
    tft.setTextDatum(MR_DATUM);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString("[ V ]", xCentang, yTeksAwal);
    
    prevIndexMenu = currentSelection;
    return;
  }

  // 2. KONDISI BERPUTAR (PARTIAL REFRESH)
  if (prevIndexMenu != currentSelection) {
    tft.setTextFont(4);
    
    int yKotakLama = yAwal + (prevIndexMenu * jarakY);
    tft.fillRect(tft.width() - 70, yKotakLama, 60, 30, TFT_BLACK);

    int yTeksBaru = yAwal + (currentSelection * jarakY) + 15;
    tft.setTextDatum(MR_DATUM);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString("[ V ]", xCentang, yTeksBaru);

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
      encoder.setCount(0);
      
      lastInteractionTime = millis(); // [BARU] Mulai hitung mundur menu purpose
      
      drawPurposeMenu(true);
    }
  } 
  else if (currentState == WAIT_CARD_BORROW) {
    // [BARU] Cek apakah mahasiswa sudah Check-In sebelum meminjam
    if (isCheckedIn) {
      FB_BorrowItem(tempBarcode, tempItemName, nim, name);
      drawMessageScreen(name + " (" + nim + ")", "sukses meminjam alat.", "", TFT_PURPLE, TFT_WHITE);
      delay(3500);
      drawIdleScreen();
    } else {
      // Jika BELUM Check-In, paksa ke menu pemilihan Purpose
      drawMessageScreen("Belum Check-In!", "Silakan pilih tujuan", "lab (purpose) dahulu", TFT_ORANGE, TFT_BLACK);
      delay(2500);
      
      tempNIM = nim;
      tempName = name;
      isPendingBorrow = true; // Tandai bahwa setelah check-in, harus meminjam
      
      currentState = SELECT_PURPOSE;
      indexMenu = 0;
      prevIndexMenu = -1;
      encoder.setCount(0);
      
      lastInteractionTime = millis(); // [BARU] Reset timeout hitung mundur menu purpose
      
      drawPurposeMenu(true);
    }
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
    
    lastInteractionTime = millis(); // [BARU] Mulai timeout menunggu kartu 25 detik
    
    drawMessageScreen(itemName, "silakan scan kartu", "untuk meminjam alat", TFT_BLUE, TFT_WHITE);
  }
}

void setup() {
  Serial.begin(115200);

  tft.init();
  encoder.attachSingleEdge(PIN_ENCODER_A, PIN_ENCODER_B);
  tft.setRotation(3);
  drawMessageScreen("", "Connecting WiFi...", "", TFT_BLACK, TFT_WHITE);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(500); }
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  
  Firebase_Init();

  nfc.begin();
  if (nfc.getFirmwareVersion()) nfc.SAMConfig(); 

  pinMode(PIN_ENCODER_A, INPUT_PULLUP);
  pinMode(PIN_ENCODER_B, INPUT_PULLUP);
  
  pinMode(PIN_TOMBOL, INPUT_PULLUP);

  encoder.attachHalfQuad(PIN_ENCODER_A, PIN_ENCODER_B);
  encoder.setCount(0); 

  Serial2.begin(SCANNER_BAUD, SERIAL_8N1, RX2_PIN, TX2_PIN);
  delay(500);
  
  drawIdleScreen();
}

void loop() {
  tampilkanJam();

  // [BARU] Pengecekan Timeout 25 Detik
  if ((currentState == SELECT_PURPOSE || currentState == WAIT_CARD_BORROW) && (millis() - lastInteractionTime >= TIMEOUT_DURATION)) {
    drawMessageScreen("Waktu Habis!", "Aksi Dibatalkan", "Kembali ke awal", TFT_RED, TFT_WHITE);
    delay(2000);
    drawIdleScreen(); // Kembali ke idle dan reset state
  }

  if (currentState == SELECT_PURPOSE) {
    static unsigned long lastEncoderMoveTime = 0;
    unsigned long currentMillis = millis();

    long newCount = encoder.getCount();
    
    if (abs(newCount) >= 1 && (currentMillis - lastEncoderMoveTime >= 150)) { 
      if (newCount < 0) { 
        indexMenu++; 
        if (indexMenu >= JUMLAH_MENU) indexMenu = 0;
      } else {
        indexMenu--; 
        if (indexMenu < 0) indexMenu = JUMLAH_MENU - 1;
      }
      
      encoder.setCount(0); 
      lastEncoderMoveTime = currentMillis; 
      lastInteractionTime = currentMillis; // [BARU] Refresh/Reset timeout saat knob diputar
    } else if (currentMillis - lastEncoderMoveTime < 150) {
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
        
        // Catat Attendance/Check-In ke DB
        FB_SetAttendance(tempNIM, true, selectedPurpose, tanggalHariIni);
        
        // [BARU] Otomatis pinjamkan alat jika asalnya dari scan barcode sebelum check-in
        if (isPendingBorrow) {
          FB_BorrowItem(tempBarcode, tempItemName, tempNIM, tempName);
          drawMessageScreen("Check-In & Pinjam", "Sukses!", tempItemName, TFT_DARKGREEN, TFT_WHITE);
        } else {
          drawMessageScreen("Sukses!", "Data Tersimpan", "", TFT_DARKGREEN, TFT_WHITE);
        }
        
        delay(2500); 
        drawIdleScreen(); // Ini akan otomatis mereset isPendingBorrow menjadi false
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