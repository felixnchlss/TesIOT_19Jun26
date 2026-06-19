#ifndef __FIREBASE_H__
#define __FIREBASE_H__

#include <Arduino.h>
#include <Firebase_ESP_Client.h>

extern FirebaseData fbdo; 
extern FirebaseConfig fbConfig;
extern FirebaseAuth fbAuth;

void Firebase_Init(); 

// Fungsi Helper untuk Absensi (Ditambahkan parameter dateStr)
String FB_GetNIM(String uid);
bool FB_GetStudent(String nim, String &name, bool &isCheckedIn);
void FB_SetAttendance(String nim, bool isCheckIn, int purpose, String dateStr);

// Fungsi Helper untuk Peminjaman Alat (Tanpa Kartu Saat Return)
String FB_GetItem(String barcode, String &itemStatus, String &borrowerID, String &borrowerName);
void FB_BorrowItem(String barcode, String itemName, String nim, String studentName);
void FB_ReturnItem(String barcode, String itemName, String borrowerID, String borrowerName);

#endif