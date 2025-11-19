#include <Wire.h>
#include <Adafruit_GFX.h> 
#include <Adafruit_SSD1306.h> 
#define OLED_RESET 5
Adafruit_SSD1306 display(OLED_RESET);

#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEServer.h>

#include <Arduino.h>

#include <WiFi.h>
#include <WiFiMulti.h>

#include <HTTPClient.h>

#include "credentials.h"

WiFiMulti wifiMulti;

int b0 = 27;
int b1 = 25;
bool running = false;
int passes = 0;

int curr_rssi = 0;
int prev_rssi = 0;
int approaching = 0;

int clear_time = 0;

int start_time = 0;
int end_time = 0;

int id = 0;

int LED0 = 14; // Debug LED

bool found = false;
BLEScan *pBLEScan;

class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) {
    // Get device name or address
    String deviceName = advertisedDevice.getName();
    String deviceAddress = advertisedDevice.getAddress().toString();

    // Serial.printf("Found: %s | RSSI: %d dBm\n",
                  // deviceAddress.c_str(), advertisedDevice.getRSSI());

    if (deviceAddress == "9c:9c:1f:c7:fa:ae") { // "9c:9c:1f:c7:67:6a") {
      int rssi = advertisedDevice.getRSSI();
      int led_strength = (rssi*2)+150;
      analogWrite(LED0, led_strength);
      Serial.printf(">>> Target device found! RSSI = %d dBm\n", rssi);
      found = true;
      prev_rssi = curr_rssi;
      curr_rssi = (((curr_rssi*10)-curr_rssi)+rssi)/10;
    }
  }
};

// Timing
void setup() {
  Serial.begin(9600);
  Serial.println("Starting program");
  
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  delay(100);
  
  display.clearDisplay();
  display.display();
  delay(100);
  
  pinMode(b0, INPUT);
  pinMode(b1, INPUT);

  for (int i=0;i<cred_c;i++) {
    wifiMulti.addAP(cred_v[i][0], cred_v[i][1]);
  }
  
  pinMode(LED0, OUTPUT);

  BLEDevice::init("ESP32_1");

  BLEServer *pServer = BLEDevice::createServer();
  
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->setScanResponse(true);
  pAdvertising->setMinPreferred(0x06); 
  pAdvertising->setMinPreferred(0x12);
  BLEDevice::startAdvertising();

  Serial.println("Advertising started!");

  pBLEScan = BLEDevice::getScan(); // create new scan
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true); 
  pBLEScan->setInterval(100);
  pBLEScan->setWindow(99);

  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true);
  pBLEScan->start(0, nullptr, false);
}

void loop() {
  if (digitalRead(b0) && digitalRead(b1)) {
    setup_mode();
  }
  if ((millis() - end_time) > 3000) {
    if ((prev_rssi > curr_rssi) && (approaching > 5)) {
      if (running) {
        if (passes < 1) {
          passes++;
          prev_rssi = 0;
        } else {
          running = false;
          approaching = 0;
          end_time = millis();
          Serial.println("Sending...");
          register_time(end_time-start_time);
        }
      } else {
        running = true;
        // passes = 0;
        start_time = millis();
        end_time = millis();
      }
    } else {
      approaching++;
      passes = 0;
    }
  }
  
  display.clearDisplay();
  
  display.setTextSize(3);    
  display.setCursor(0,0);
  display.setTextColor(WHITE);
  if (running) {
    print_time(millis()-start_time);
  } else {
    print_time(end_time-start_time);
    }
  display.display();

  Serial.printf("clear: %d, running: %s, passes: %d, app: %d, cr: %d, pr: %d\n", clear_time, running ? "true" : "false", passes,approaching,curr_rssi,prev_rssi);
  if ((millis()-clear_time) > 250) {
    clear_time = millis();
    pBLEScan->clearResults();
    Serial.printf("Clearing: %s\n", found ? "true" : "false");
    if (!found) {
      digitalWrite(LED0, LOW);
      curr_rssi = 0;
      prev_rssi = 0;
    } else {
      found = false;
    }
  }
}

void print_time(int time_ms) {
  int time_m = floor(time_ms/1000/60);
  int time_s = floor(time_ms/1000) - (time_m * 60);
  int time_100 = floor(time_ms/100) - (time_s * 10) - (time_m * 600);
  String text = String(time_m) + ":" + String(time_s) + "." + String(time_100);
  display.println(text);
}

void setup_mode()  {
  int digit = 0;
  display.clearDisplay();
  display.display();
  while (digitalRead(b0) && digitalRead(b1)) {}

  while (!(digitalRead(b0) && digitalRead(b1))) {
    display.clearDisplay();
    display.setCursor(0,0);
    display.setTextColor(WHITE);
    display.printf("%05d", id);
    display.setCursor(18*(4-digit),0);
    display.setTextColor(BLACK, WHITE);
    display.printf("%d", (int)(id/pow(10, digit))%10);
    display.display();
    if (digitalRead(b0)) {
      digit = (digit + 1) % 5;
      while (digitalRead(b0) && !digitalRead(b1)) {}
    } else if (digitalRead(b1)) {
      if ((int)(id/pow(10, digit))%10 == 9) {
        id -= pow(10, digit+1);
      }
      id += pow(10, digit);
      while (digitalRead(b1) && !digitalRead(b0)) {}
    }
  }

  while (digitalRead(b0) && digitalRead(b1)) {}
  return;
}

void register_time(int time_ms) {
  if (wifiMulti.run() == WL_CONNECTED) {
    HTTPClient http;
    
    http.begin("http://10.73.206.54:8080/api/time/add");
    
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", API_key);
    String payload = "{\"id\":" + String(id) + ", \"time\":" + String(time_ms) + "}";
    
    int httpCode = http.POST(payload);
    
    http.end();
  }
}
