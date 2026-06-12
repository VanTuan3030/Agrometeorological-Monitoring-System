#include <SPI.h>
#include <LoRa.h>
#include <ESP8266WiFi.h>
#include <WiFiManager.h> // THÊM THƯ VIỆN NÀY ĐỂ ĐỔI WIFI TỪ ĐIỆN THOẠI
#include <FirebaseESP8266.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <time.h> 

// Cấu hình tài khoản Firebase
#define FIREBASE_HOST "quangtraciot-default-rtdb.asia-southeast1.firebasedatabase.app"
#define FIREBASE_AUTH "mMwQKqzUesiHfS1WuJNgVE4eH4HTufDj22WPBk26"

// Cấu hình chân kết nối LoRa và màn hình OLED SH1106
#define ss 15   
#define rst 16  
#define dio0 4  
#define i2c_Address 0x3c
Adafruit_SH1106G display = Adafruit_SH1106G(128, 64, &Wire, -1);

FirebaseData firebaseData;
FirebaseData firebaseDataControl;
FirebaseAuth auth;
FirebaseConfig config;

int currentPage = 1;
float doAm = 0, doPH = 0, tocDoGio = 0, luongMua = 0;
bool den = false, maiChe = false, tuoiNuoc = false, phunPhan = false;

int timezone = 7 * 3600;
int dst = 0; 

unsigned long lastControlCheck = 0;
const long controlInterval = 300; 

// Prototypes
void sendControlToSTM32();
void updateFirebaseSensors();
void updateFirebaseDevices();
void checkAppControl();
void drawUI();
void drawDevice(int x, int y, String name, bool state);
String getTimeString(String format);
void startWiFiConfig();

void setup() {
  Serial.begin(115200);
  Wire.begin(0, 5);
  
  if (!display.begin(i2c_Address, true)) while (1);

  // Hiển thị màn hình chờ kết nối WiFi
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 20); display.print("DANG KET NOI WIFI...");
  display.setCursor(0, 40); display.print("Vui long doi...");
  display.display();
  
  // ==========================================
  // KHỞI TẠO WIFI MANAGER
  // ==========================================
  WiFiManager wifiManager;
  
  // Tự động kết nối lại WiFi cũ, nếu không có sẽ tự phát ra WiFi "ESP_QuangTrac"
  bool res = wifiManager.autoConnect("ESP_QuangTrac");
  if(!res) {
    Serial.println("Loi ket noi WiFi!");
  }

  // Nếu tới được đây tức là đã kết nối WiFi thành công
  display.clearDisplay();
  display.setCursor(0, 20); display.print("WIFI DA KET NOI!");
  display.setCursor(0, 40); display.print(WiFi.localIP().toString());
  display.display();
  delay(2000);

  configTime(timezone, dst, "pool.ntp.org", "time.nist.gov");
  while (time(nullptr) < 1000000) { delay(500); }

  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
  
  // ==========================================
  // CẤU HÌNH LORA TRUYỀN XA VỚI SF11
  // ==========================================
  LoRa.setPins(ss, rst, dio0);
  if (!LoRa.begin(433E6)) while (1);
  
  LoRa.setSpreadingFactor(11);     // Đổi sang SF11: Điểm cân bằng giữa tốc độ nút bấm và khoảng cách
  LoRa.setSignalBandwidth(125E3);  // Băng thông tiêu chuẩn 125kHz giúp giữ độ nhạy thu tốt
  LoRa.setTxPower(20);             // Tăng công suất phát của Gateway lên cực đại 20dBm
  
  LoRa.setSyncWord(0x12);
  LoRa.enableCrc();
  LoRa.receive(); 
}

void loop() {
  // 1. Nhận gói dữ liệu cảm biến từ STM32
  int packetSize = LoRa.parsePacket();
  if (packetSize == 20) { 
    LoRa.readBytes((uint8_t*)&doAm, 4);
    LoRa.readBytes((uint8_t*)&doPH, 4);
    LoRa.readBytes((uint8_t*)&tocDoGio, 4);
    LoRa.readBytes((uint8_t*)&luongMua, 4);
    
    den = (LoRa.read() == 1);
    maiChe = (LoRa.read() == 1);
    tuoiNuoc = (LoRa.read() == 1);
    phunPhan = (LoRa.read() == 1);
    
    updateFirebaseSensors();
  }

  // 2. Đọc lệnh từ App Firebase
  if (millis() - lastControlCheck > controlInterval) {
    lastControlCheck = millis();
    checkAppControl();
  }

  // 3. XỬ LÝ NÚT BẤM VÀ ĐỔI TRANG OLED
  int val = analogRead(A0);
  if (val < 1000) { 
    if (val < 150) { 
      unsigned long startPress = millis();
      bool isLongPress = false;

      while (analogRead(A0) < 150) { 
        if (millis() - startPress >= 5000) { 
          isLongPress = true;
          startWiFiConfig(); 
          break; 
        }
        delay(10);
      }

      if (!isLongPress) {
        currentPage++;
        if (currentPage > 3) currentPage = 1;
      }
    } 
    else if (val < 620) { currentPage = 3; den = !den; updateFirebaseDevices(); sendControlToSTM32(); }
    else if (val < 750) { currentPage = 3; maiChe = !maiChe; updateFirebaseDevices(); sendControlToSTM32(); }
    else if (val < 820) { currentPage = 3; tuoiNuoc = !tuoiNuoc; updateFirebaseDevices(); sendControlToSTM32(); }
    else if (val < 950) { currentPage = 3; phunPhan = !phunPhan; updateFirebaseDevices(); sendControlToSTM32(); }

    while(analogRead(A0) < 1000) delay(10); 
  }

  drawUI();
}

void startWiFiConfig() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 10); display.print("CHE DO CAI DAT WIFI");
  display.setCursor(0, 30); display.print("Bat WiFi dien thoai");
  display.setCursor(0, 45); display.print("Ket noi mang:");
  display.setCursor(0, 55); display.print("ESP_QuangTrac");
  display.display();

  WiFiManager wifiManager;
  if (!wifiManager.startConfigPortal("ESP_QuangTrac")) {
    Serial.println("Timeout, khong cai dat duoc");
    delay(3000);
    ESP.restart(); 
  }

  display.clearDisplay();
  display.setCursor(0, 20); display.print("LUU WIFI THANH CONG!");
  display.setCursor(0, 40); display.print("Dang khoi dong lai...");
  display.display();
  delay(3000);
  ESP.restart(); 
}

void sendControlToSTM32() {
  uint8_t ctrlData[4];
  ctrlData[0] = den ? 1 : 0;
  ctrlData[1] = maiChe ? 1 : 0;
  ctrlData[2] = tuoiNuoc ? 1 : 0;
  ctrlData[3] = phunPhan ? 1 : 0;

  // CẢI TIẾN: Phát lặp 2 lần liên tục ở cấu hình SF11 để chống hụt/mất gói lệnh điều khiển
  for (int i = 0; i < 2; i++) {
    LoRa.beginPacket();
    LoRa.write(ctrlData, 4);
    LoRa.endPacket(); 
    delay(40); // Nghỉ ngắn giữa các lần phóng sóng
  }
  
  LoRa.receive(); // Đưa chip về lại trạng thái nhận dữ liệu cảm biến
}

void updateFirebaseSensors() {
  String ngayHienTai = getTimeString("%Y-%m-%d");
  String gioHienTai = getTimeString("%H:%M:%S");

  FirebaseJson jsonSensors;
  jsonSensors.set("doAm", doAm);
  jsonSensors.set("doPH", doPH);
  jsonSensors.set("tocDoGio", tocDoGio);
  jsonSensors.set("luongMua", luongMua);
  jsonSensors.set("thoiGian", gioHienTai);

  Firebase.setJSON(firebaseData, "/Current", jsonSensors);
  Firebase.setJSON(firebaseData, "/History/" + ngayHienTai + "/" + gioHienTai, jsonSensors);
}

void updateFirebaseDevices() {
  FirebaseJson jsonThietBi;
  jsonThietBi.set("mayBom", tuoiNuoc);   
  jsonThietBi.set("quatHut", maiChe);   
  jsonThietBi.set("denSuoi", den);      
  jsonThietBi.set("heThongTuoi", phunPhan); 

  Firebase.setJSON(firebaseData, "/ThietBi", jsonThietBi);
}

void checkAppControl() {
  if (Firebase.getJSON(firebaseDataControl, "/ThietBi")) {
    FirebaseJson &json = firebaseDataControl.jsonObject();
    FirebaseJsonData data;
    bool hasChange = false;

    json.get(data, "denSuoi");
    if (data.success && den != data.boolValue) { den = data.boolValue; hasChange = true; }
    
    json.get(data, "mayBom");
    if (data.success && tuoiNuoc != data.boolValue) { tuoiNuoc = data.boolValue; hasChange = true; }
    
    json.get(data, "quatHut");
    if (data.success && maiChe != data.boolValue) { maiChe = data.boolValue; hasChange = true; }
    
    json.get(data, "heThongTuoi");
    if (data.success && phunPhan != data.boolValue) { phunPhan = data.boolValue; hasChange = true; }

    if (hasChange) sendControlToSTM32();
  }
}

String getTimeString(String format) {
  time_t now = time(nullptr);
  struct tm* timeInfo = localtime(&now);
  char buf[64];
  strftime(buf, sizeof(buf), format.c_str(), timeInfo);
  return String(buf);
}

void drawUI() {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(22, 0); display.print("HETHONG DONG BO");
  display.drawLine(0, 12, 128, 12, SH110X_WHITE);

  if (currentPage == 1) {
    display.setCursor(0, 22); display.print("DO AM DAT:");
    display.setCursor(75, 22); display.print(doAm, 1); display.print("%");
    display.drawRoundRect(0, 32, 128, 8, 2, SH110X_WHITE);
    int barWidth = (int)(doAm * 1.24);
    display.fillRect(2, 34, (barWidth > 124 ? 124 : barWidth), 4, SH110X_WHITE);
    display.setCursor(0, 48); display.print("CHI SO PH:");
    display.setTextSize(2); display.setCursor(75, 45); display.print(doPH, 1);
  } else if (currentPage == 2) {
    display.setCursor(0, 22); display.print("> GIO: "); display.print(tocDoGio, 1); display.print(" km/h");
    display.setCursor(0, 45); display.print("> MUA: "); display.print(luongMua, 1); display.print(" mm");
  } else if (currentPage == 3) {
    drawDevice(0, 18, "DEN", den);
    drawDevice(65, 18, "MAI CHE", maiChe);
    drawDevice(0, 40, "TUOI", tuoiNuoc);
    drawDevice(65, 40, "PHUN", phunPhan);
  }
  display.display();
}

void drawDevice(int x, int y, String name, bool state) {
  display.setTextSize(1);
  display.setCursor(x, y); display.print(name);
  if (state) {
    display.fillRect(x, y + 8, 45, 10, SH110X_WHITE);
    display.setTextColor(SH110X_BLACK); display.setCursor(x+5, y+9); display.print(" ON");
    display.setTextColor(SH110X_WHITE);
  } else {
    display.drawRect(x, y + 8, 45, 10, SH110X_WHITE);
    display.setCursor(x+5, y+9); display.print(" OFF");
  }
}