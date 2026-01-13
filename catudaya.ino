#include <Wire.h>
#include <Adafruit_INA219.h> // Library untuk sensor INA219
Adafruit_INA219 ina219; // Objek INA219 untuk pengukuran tegangan, arus, dan daya
//===========================
float shuntvoltage = 0; //Tegangan pada shunt resistor (dalam mV)
float busvoltage = 0; // Tegangan pada bus (dalam V)
float current_mA = 0; // Arus yang mengalir (dalam mA)
float loadvoltage = 0; // Tegangan beban (dalam V)
float power_mW = 0; // Daya yang digunakan (dalam mW)
float kapasitas = 0; // Kapasitas baterai (dalam %)
int alarm; // Status alarm untuk notifikasi penuh
//=========================== Library untuk WiFi dan Telegram Bot
#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
//============================= Library untuk Sensor suhu dan WiFiManager
#include <OneWire.h>
#include <DallasTemperature.h>
#define suhu 2
OneWire oneWire(suhu);
DallasTemperature sensors(&oneWire);
float temp = 0;
float hum = 0;
#include <WiFiManager.h>
WiFiManager pilihWifi;
//============================= Konfigurasi WiFi dan Telegram Bot
#define WIFI_SSID "" //Nama wifi
#define WIFI_PASSWORD "" //Password wifi
#define BOT_TOKEN "6800002108:AAGa5lWV_viCuYIxE2T16VstjACKgkvQd_I" //token bot
#define CHAT_ID "1089544662" //id bot
const unsigned long BULK_MESSAGES_MTBS = 1500;      
const unsigned int MESSAGES_LIMIT_PER_SECOND = 25;  
const unsigned long BOT_MTBS = 1000;

WiFiClientSecure secured_client;
X509List cert(TELEGRAM_CERTIFICATE_ROOT);
UniversalTelegramBot bot(BOT_TOKEN, secured_client);
//=============================
unsigned long bot_lasttime;  // Waktu terakhir pemindaian pesan 

//================== Mode relay untuk pengisian daya
enum relayMode {
  AUTO, // Mode otomatis
  ON_MANUAL, // Mode manual ON
  OFF_MANUAL // Mode manual OFF
};

//================= Struktur untuk relay
struct relay {
  int pin; // Pin yang digunakan relay
  boolean state; // Status relay (ON/OFF)
  relayMode mode; // Mode relay
};
relay relay = { 12, false, AUTO }; // Inisialisasi relay 
int notif = 14; // Pin untuk notifikasi penuh
int led = 13; // Pin untuk LED indicator

//============================= Fungsi untuk membaca data sensor
int getUpdateTempData() {
  shuntvoltage = ina219.getShuntVoltage_mV(); //Membaca tegangan shunt
  busvoltage = ina219.getBusVoltage_V(); //Membaca tegangan bus
  current_mA = ina219.getCurrent_mA(); //Membaca arus 
  power_mW = ina219.getPower_mW(); //Membaca daya
  loadvoltage = busvoltage + (shuntvoltage / 1000); //Hitung tegangan beban
  kapasitas = mapfloat(busvoltage, 2.80, 4.16, 0, 100); //Hitung kapasitas baterai (%)  
  return kapasitas;
}
//============================== Fungsi untuk mengecek suhu
void temperatur() {
  sensors.requestTemperatures();
  temp = sensors.getTempCByIndex(0);
  hum = sensors.getTempFByIndex(0);
}
//============================== Fungsi untuk mengontrol relay

void updateRelay() {
  if (relay.mode == AUTO) { //Mode otomatis
    if (kapasitas > 100 && alarm == 1) {
      relay.state = true;  //Matikan relay saat penuh
      digitalWrite(relay.pin, !relay.state);
    } else if (kapasitas < 10 && alarm == 0) {
      relay.state = false;  //Hidupkan relay saat belum penuh
      digitalWrite(relay.pin, !relay.state);
    } else {
    }
  } else if (relay.mode == ON_MANUAL) { //Mode manual ON
    relay.state = true;
    digitalWrite(relay.pin, !relay.state);
  } else { //Mode manual OFF
    relay.state = false;
    digitalWrite(relay.pin, !relay.state);
  }
}
//============Fungsi untuk menangani pesan baru dari bot Telegram
void handleNewMessages(int numNewMessages) {
  Serial.print("handleNewMessages ");
  Serial.println(numNewMessages);
  for (int i = 0; i < numNewMessages; i++) {
    String chat_id = bot.messages[i].chat_id;
    String text = bot.messages[i].text;
    Serial.println(chat_id);
    if (chat_id == CHAT_ID) { //Verifikasi ID chat
      String from_name = bot.messages[i].from_name;
      if (from_name == "") {
        from_name = "Guest";
      }
      if (text == "/Kondisi") { //Perintah untuk membaca kondisi
        String message = "Batre: " + String(busvoltage) + " V\nCurrent: " + String(current_mA) + " mA\nPower: " + String(power_mW) + " mW\nKapasitas: " + String(kapasitas) + " %\nSuhu: " + String(temp) + " *C\n";
        if (relay.mode == AUTO) {
          if (relay.state == true) {
            message += "Charging : OFF (AUTO)\n";
          } else {
            message += "Charging : ON (AUTO)\n";
          }
        } else if (relay.mode == ON_MANUAL) {
          message += "Charging : ON (MANUAL)\n";
        } else {
          message += "Charging : OFF(MANUAL)\n";
        }
        bot.sendMessage(chat_id, message);
      }
      if (text == "/Auto") {
        relay.mode = AUTO;
        bot.sendMessage(chat_id, "Charging Mode Auto", "");
      }
      if (text == "/ManualOn") {
        relay.mode = ON_MANUAL;
        bot.sendMessage(chat_id, "Charging Manual On", "");
      }
      if (text == "/ManualOff") {
        relay.mode = OFF_MANUAL;
        bot.sendMessage(chat_id, "Charging Manual Off", "");
      }
      if (text == "/start") {
        String welcome = "Welcome, " + from_name + ".\n";
        welcome += "Smart Charging Berbasis IOT.\n\n";
        welcome += "/Kondisi : Pembacaan Sensor\n";
        welcome += "/Auto : Auto On\n";
        welcome += "/ManualOn : Manual On\n";
        welcome += "/ManualOff : Manual Off\n";
        bot.sendMessage(chat_id, welcome);
      }
    }
  }
}
//========================== Fungsi setup untuk inisialisasi
void setup() {
  Serial.begin(9600); // Inisialisasi komunikasi serial
  sensors.begin(); // Mengaktifkan komunikasi dengan sensor DS18B20 melalui protokol OneWire.
  pinMode(led, OUTPUT); // Konfigurasi pin LED 
  pinMode(notif, INPUT); // Konfigurasi pin notifikasi
  pinMode(relay.pin, OUTPUT); // Konfigurasi pin relay
  digitalWrite(relay.pin, relay.state); // Set default relay
  digitalWrite(led, HIGH);
  Serial.println("Connecting To Wifi");
  long startConnecting = millis();
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.mode(WIFI_STA);
    pilihWifi.autoConnect("Smart Charging New", ""); //BISA GANTI NAMA WIFI
    while (WiFi.status() != WL_CONNECTED && millis() <= startConnecting + 5000) {
      delay(100);
    }
    if (WiFi.status() != WL_CONNECTED && millis() <= startConnecting + 5000) {
      Serial.println("Connection Wifi Failed");
    } else {
      Serial.println(WiFi.localIP());
      Serial.println("=> Connected");
    }
  }
  while (!Serial) {
    delay(1);
  }
  Serial.println("Hello!");
  if (!ina219.begin()) { // Inisialisasi sensor INA219
    Serial.println("Failed to find INA219 chip");
    while (1) { delay(10); }
  }
  configTime(0, 0, "pool.ntp.org");       // get UTC time via NTP
  secured_client.setTrustAnchors(&cert);  // Add root certificate for api.telegram.org
  bot.sendMessage(CHAT_ID, "Perangkat Sudah Siap", "");
}
//================================ Fungsi loop utama

void loop() {
  digitalWrite(led, LOW); // Hidupkan LED
  if (kapasitas > 100) {
    kapasitas = 100; // Pastikan kapasitas baterai tidak melebihi 100%
  }
  alarm = digitalRead(notif); // Baca status notifikasi
  if (alarm == 1) {
    Serial.println(alarm); // Cetak status alarm ke Serial Monitor
    Serial.println("BATRE FULL");// Indikasi bahwa baterai telah penuh
    String e = "Kapasitas Batre : ";
    e += (kapasitas); // Tambahkan nilai kapasitas baterai ke pesan
    e += (" %");
    e += " \n";
    e += "Batre Sudah Penuh\n";// Informasi tambahan untuk pesan
    bot.sendMessage(CHAT_ID, e, "");// Kirim pesan ke Telegram melalui bot
    Serial.println("Mengirim data sensor ke telegram");
  }
  if (millis() - bot_lasttime > BOT_MTBS) {
    int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    while (numNewMessages) {
      Serial.println("got response");
      handleNewMessages(numNewMessages);
      numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    }
    bot_lasttime = millis();
  }
  getUpdateTempData(); //Perbarui data sensor
  temperatur(); // Memanggil fungsi temperatur
  updateRelay(); //Perbarui status relay
  Serial.print("Bus Voltage:   ");// Cetak informasi sensor ke Serial Monitor untuk debugging
  Serial.print(busvoltage);
  Serial.println(" V");
  Serial.print("Shunt Voltage: ");
  Serial.print(shuntvoltage);
  Serial.println(" mV");
  Serial.print("Load Voltage : ");
  Serial.print(loadvoltage);
  Serial.println(" V");
  Serial.print("Current      : ");
  Serial.print(current_mA);
  Serial.println(" mA");
  Serial.print("Power        : ");
  Serial.print(power_mW);
  Serial.println(" mW");
  Serial.print("Kapasitas    : ");
  Serial.print(kapasitas);
  Serial.println(" %");
  Serial.print("Suhu         : ");
  Serial.print(temp);
  Serial.println(" c");
  Serial.println("");
  Serial.print("notif : ");
  Serial.println(alarm);
}
//======================================================================
float mapfloat(float x, float in_min, float in_max, float out_min, float out_max) {
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}
