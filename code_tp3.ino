#include <Wire.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <LiquidCrystal_I2C.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>
#define printByte(args)  write(args);

constexpr char SERVICE_UUID[] = "4fafc201-1fb5-459e-8fcc-c5c9c331914b";
constexpr char CODE_UUID[] = "beb5483e-36e1-4688-b7f5-ea07361b26a8";
constexpr char ALLCLEAR_UUID[] = "19B10000-E8F2-537E-4F6C-D104768A1214";


BLECharacteristic *pCodeChar;
BLECharacteristic *pAllClear;


byte cols[3] {17, 18, 19};
byte rows[4] {35, 34, 39, 36};

char values[4][3] {
  {'1', '2', '3'},
  {'4', '5', '6'},
  {'7', '8', '9'},
  {'*', '0', '#'}
};
String code {""};

bool allClear {false};
bool doorOpen = false;

byte buzzer {4};
byte door {26};

LiquidCrystal_I2C lcd(0x3f, 16, 2);

class ServerCallbacks : public BLEServerCallbacks {
	void onConnect(BLEServer* server) override {
	}

	void onDisconnect(BLEServer *pServer) override{
		pServer->getAdvertising()->start();
	}
};

void task_KeyPad(void* parameter){
  for(;;){
    for (int i = 0; i < 3; i++) {
      int row = 5;
      digitalWrite(cols[i], HIGH);
      for (int r = 0; r < 4; r++) {
        if (digitalRead(rows[r]) == HIGH){
          row = r;
          break;
        }
      }
      if (row != 5) {
        char val = values[row][i];
        if (val == '*'){
          code = "";
          lcd.setCursor(0, 0);
          lcd.clear();
        }
        else if(val == '#') {
          uint8_t pending = 3;
          pAllClear->setValue(&pending, 1);
          pCodeChar->setValue(code);
          pCodeChar->notify();
          code = "";
          int timeout = 0;
          uint8_t *v = pAllClear->getData();
          while (*v == 3 && timeout < 500) { 
            delay(10);
            v = pAllClear->getData();
            timeout++;
          }
          allClear = *v == 1;
          lcd.setCursor(0, 0);
          lcd.clear();
        }
        else {
          code += val;
          if (code.length() == 1){
            lcd.setCursor(0, 0);
          }
          lcd.print("#");
          Serial.println(code);
          if (code.length() == 7) {
            lcd.setCursor(0, 0);
            lcd.clear();
            code = "";
          }
        }
        while (digitalRead(rows[row]) == HIGH)
        {
          delay(10);
        }
        break;
      }
      digitalWrite(cols[i], LOW);
      delay(10);
    }
  }
}


void setup() {


  // put your setup code here, to run once:
  BLEDevice::init("BogdanJustin32");
  BLEServer* server = BLEDevice::createServer(); 
  server->setCallbacks(new ServerCallbacks());
  BLEService *pService = server->createService(SERVICE_UUID);
  pCodeChar = pService->createCharacteristic(
		CODE_UUID,
		BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  pCodeChar->addDescriptor(new BLE2902());
  pAllClear = pService->createCharacteristic(
		ALLCLEAR_UUID,
		BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE);
  pAllClear->setValue(0);
  pAllClear->addDescriptor(new BLE2902());
	pCodeChar->setValue(0);
  pService->start();
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
	pAdvertising->addServiceUUID(SERVICE_UUID);
	pAdvertising->setScanResponse(true);
	pAdvertising->start(); // Essential line!



  Serial.begin(115200);
  for (int i = 0; i< 3 ; i++ ) {
    pinMode(cols[i], OUTPUT);
    digitalWrite(cols[i], LOW);
  }
  for (byte r = 0; r < 4; r++) {
    pinMode(rows[r], INPUT_PULLDOWN);
  }
  pinMode(door, INPUT_PULLDOWN);
  pinMode(buzzer, OUTPUT);
  xTaskCreatePinnedToCore(
    task_KeyPad,
    "task_KeyPad",
    4096,
    NULL,
    2,
    NULL,
    0
  );

  lcd.init(); // Initialize the LCD
	lcd.backlight(); // Turn on the backlight
	lcd.clear();
  lcd.home();
}

void loop() {
  // put your main code here, to run repeatedly:
  if (allClear) {
    for(int i = 0; i <100; i++) {
      if (digitalRead(door) == LOW) {
        doorOpen = true;
        break;
      }
      Serial.println(i);
      delay(100);
    }
    if (!doorOpen) {
      allClear = false;
    }
  }
  if (doorOpen) {
    for (int i = 0; i < 200; i++) {
      if (digitalRead(door) == HIGH) {
        doorOpen = false;
        allClear = false;
        break;
      }
      Serial.println(i);
      delay(100);
    }
    if (doorOpen){
      while (digitalRead(door) == LOW) {
        tone(buzzer, 1000);
        delay(100);
      }
      noTone(buzzer);
      doorOpen = false;
      allClear = false;
    }
    
  }

}

