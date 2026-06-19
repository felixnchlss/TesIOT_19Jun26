#ifndef __DEVICE_H__
#define __DEVICE_H__

#include <Arduino.h>
#include <TFT_eSPI.h>

// --- Deklarasi State Machine (Alur UI) ---
enum AppState { 
  IDLE,               // Menunggu input kartu / barcode
  SELECT_PURPOSE,     // Menunggu user memilih purpose setelah check-in
  WAIT_CARD_BORROW    // Menunggu kartu untuk konfirmasi pinjam barang
};

// --- Variabel Eksternal (Menjembatani main.cpp & firebase.cpp) ---
extern TFT_eSPI tft;
extern AppState currentState;
extern void drawIdleScreen();

// --- Konfigurasi Pin Rotary Encoder ---
#define PIN_ENCODER_A 32  
#define PIN_ENCODER_B 13  
#define PIN_TOMBOL 14     

// --- Konfigurasi Pin Dummy PN532 ---
#define PN532_IRQ   2 
#define PN532_RESET 3 

// --- Konfigurasi Barcode Scanner GM67 ---
#define RX2_PIN 16  
#define TX2_PIN 17  
#define SCANNER_BAUD 9600

#endif