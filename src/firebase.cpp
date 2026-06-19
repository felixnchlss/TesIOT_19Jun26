#include "firebase.h" 
#include "device.h" 

#define FIREBASE_HOST "iot-class08-athanasia-default-rtdb.firebaseio.com" 
#define FIREBASE_AUTH "r5xHK5wrakthvdNJKQkuM2aNNzo9Xl0MfzFsO8tn" 

FirebaseData fbdo;          
FirebaseConfig fbConfig;    
FirebaseAuth fbAuth;   

void Firebase_Init() { 
  fbConfig.host = FIREBASE_HOST; 
  fbConfig.signer.tokens.legacy_token = FIREBASE_AUTH; 
  Firebase.begin(&fbConfig, &fbAuth); 
  Firebase.reconnectWiFi(true); 
  fbdo.setResponseSize(1024); 
  Firebase.RTDB.setwriteSizeLimit(&fbdo, "small"); 
} 

String FB_GetNIM(String uid) {
  if (!Firebase.ready()) return "";
  String path = "/cardIDtostudentNo/" + uid;
  if (Firebase.RTDB.getString(&fbdo, path.c_str())) {
    if (fbdo.dataType() == "string") return fbdo.stringData();
  }
  return "";
}

bool FB_GetStudent(String nim, String &name, bool &isCheckedIn) {
  if (!Firebase.ready()) return false;
  String namePath = "/users/" + nim + "/studentName";
  String checkPath = "/users/" + nim + "/isStudentCheckedIn";
  
  if (Firebase.RTDB.getString(&fbdo, namePath.c_str())) name = fbdo.stringData();
  else return false;
  
  if (Firebase.RTDB.getBool(&fbdo, checkPath.c_str())) isCheckedIn = fbdo.boolData();
  return true;
}

void FB_SetAttendance(String nim, bool isCheckIn, int purpose, String dateStr) {
  if (!Firebase.ready()) return;
  String checkInPath = "/users/" + nim + "/isStudentCheckedIn";
  Firebase.RTDB.setBool(&fbdo, checkInPath.c_str(), isCheckIn);

  // 🌟 Update unik subkey ke /dailyCheckIns/ saat Clocked In saja
  if (isCheckIn && dateStr != "") {
    String uniqueDailyLogPath = "/dailyCheckIns/" + dateStr + "/" + nim;
    Firebase.RTDB.setBool(&fbdo, uniqueDailyLogPath.c_str(), true);
  }

  String logPath = "/users/" + nim + "/attendanceHistory";
  FirebaseJson logData;
  logData.add("statusText", isCheckIn ? "Clocked In" : "Clocked Out");
  
  if (isCheckIn && purpose >= 1 && purpose <= 6) {
    logData.add("purpose", purpose); 
  }
  
  FirebaseJson timestampObj;
  timestampObj.set(".sv", "timestamp"); 
  logData.set("timestamp", timestampObj); 
  
  Firebase.RTDB.pushJSON(&fbdo, logPath.c_str(), &logData);
}

// --- FUNGSI TOOLS & PEMINJAMAN ---

String FB_GetItem(String barcode, String &itemStatus, String &borrowerID, String &borrowerName) {
  if (!Firebase.ready()) return "";
  String path = "/tools/" + barcode;
  
  if (Firebase.RTDB.getJSON(&fbdo, path.c_str())) {
    if (fbdo.dataType() == "json") {
      FirebaseJson &json = fbdo.to<FirebaseJson>();
      FirebaseJsonData nameData, statusData, idData, bNameData;
      
      if (json.get(nameData, "name")) { } 
      else if (json.get(nameData, "itemName")) { }

      if (json.get(statusData, "itemStatus")) itemStatus = statusData.stringValue;
      else itemStatus = "available"; 
      
      if (json.get(idData, "currentBorrowerID")) borrowerID = idData.stringValue;
      else borrowerID = "";
      
      if (json.get(bNameData, "currentBorrowerName")) borrowerName = bNameData.stringValue;
      else borrowerName = "";

      return nameData.stringValue;
    }
  }
  itemStatus = "available";
  borrowerID = "";
  borrowerName = "";
  return "Tool-" + barcode; 
}

void FB_BorrowItem(String barcode, String itemName, String nim, String studentName) {
  if (!Firebase.ready()) return;
  
  String path = "/tools/" + barcode;
  FirebaseJson toolData;
  toolData.set("name", itemName);
  toolData.set("toolID", barcode);
  toolData.set("itemStatus", "borrowed");
  toolData.set("currentBorrowerID", nim);
  toolData.set("currentBorrowerName", studentName);
  
  FirebaseJson timestampObj;
  timestampObj.set(".sv", "timestamp");
  toolData.set("lastUpdated", timestampObj);

  Firebase.RTDB.updateNode(&fbdo, path.c_str(), &toolData);

  // 🌟 FIX: Use Firebase Server-Side Increment Object
  String statPath = "/tools/" + barcode + "/toolBorrowCount";
  FirebaseJson incrementObj;
  incrementObj.set(".sv/increment", 1);
  Firebase.RTDB.setJSON(&fbdo, statPath.c_str(), &incrementObj);

  // --- Historical logs push below ---
  String logPath = "/borrowingLog";
  FirebaseJson logData;
  logData.add("toolID", barcode);
  logData.add("name", itemName);
  logData.add("currentBorrowerID", nim);
  logData.add("currentBorrowerName", studentName);
  logData.add("action", "Borrowed");
  logData.set("timestamp", timestampObj); 
  
  Firebase.RTDB.pushJSON(&fbdo, logPath.c_str(), &logData);
}

// void FB_BorrowItem(String barcode, String itemName, String nim, String studentName) {
//   if (!Firebase.ready()) return;
  
//   String path = "/tools/" + barcode;
//   FirebaseJson toolData;
//   toolData.set("name", itemName);
//   toolData.set("toolID", barcode);
//   toolData.set("itemStatus", "borrowed");
//   toolData.set("currentBorrowerID", nim);
//   toolData.set("currentBorrowerName", studentName);
  
//   FirebaseJson timestampObj;
//   timestampObj.set(".sv", "timestamp");
//   toolData.set("lastUpdated", timestampObj);

//   Firebase.RTDB.updateNode(&fbdo, path.c_str(), &toolData);

//   String logPath = "/borrowingLog";
//   FirebaseJson logData;
//   logData.add("toolID", barcode);
//   logData.add("name", itemName);
//   logData.add("currentBorrowerID", nim);
//   logData.add("currentBorrowerName", studentName);
//   logData.add("action", "Borrowed");
//   logData.set("timestamp", timestampObj); 
  
//   Firebase.RTDB.pushJSON(&fbdo, logPath.c_str(), &logData);
// }

void FB_ReturnItem(String barcode, String itemName, String borrowerID, String borrowerName) {
  if (!Firebase.ready()) return;
  
  String path = "/tools/" + barcode;
  FirebaseJson toolData;
  toolData.set("itemStatus", "available");
  toolData.set("currentBorrowerID", "");
  toolData.set("currentBorrowerName", "");
  
  FirebaseJson timestampObj;
  timestampObj.set(".sv", "timestamp");
  toolData.set("lastUpdated", timestampObj);

  Firebase.RTDB.updateNode(&fbdo, path.c_str(), &toolData);

  String logPath = "/borrowingLog";
  FirebaseJson logData;
  logData.add("toolID", barcode);
  logData.add("name", itemName);
  logData.add("currentBorrowerID", borrowerID);     
  logData.add("currentBorrowerName", borrowerName); 
  logData.add("action", "Returned"); 
  logData.set("timestamp", timestampObj); 
  
  Firebase.RTDB.pushJSON(&fbdo, logPath.c_str(), &logData);
}