#include <esp_now.h>
#include <WiFi.h>
#include <SPI.h>
#include <RadioLib.h>

// Put these in a shared header used by ALL four boards
enum PacketType : uint8_t { Pressure = 1, Humidity = 2, Light = 3 };

typedef struct __attribute__((packed)) {
  uint8_t type; // Pressure
  float   temp_p;
  int32_t pres;
  float   alt;
  float   sea_pres;
  float   real_alt;
} Pressure_Data;

typedef struct __attribute__((packed)) {
  uint8_t type; // Humidity
  float   temp_h;
  float   humidity;
} Humidity_Data;

typedef struct __attribute__((packed)) {
  uint8_t type;// Light
  float   temp_l;
  float   light;
} Light_Data;

#define LORA_NSS  41
#define LORA_DIO1 39
#define LORA_RST  42
#define LORA_BUSY 40

SX1262 radio = new Module(LORA_NSS, LORA_DIO1, LORA_RST, LORA_BUSY);

constexpr size_t MAX_PKT = 32;
struct Packet { uint8_t len; uint8_t data[MAX_PKT]; };
QueueHandle_t txQueue;

void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len < 1 || len > (int)MAX_PKT) return;

  size_t expected;
  switch (data[0]) {
    case Pressure: 
      expected = sizeof(Pressure_Data);
      break;
    case Humidity: 
      expected = sizeof(Humidity_Data); 
      break;
    case Light:    
      expected = sizeof(Light_Data);    
      break;
    default: 
      return;
  }
  if ((size_t)len != expected) return;

  Packet p;
  p.len = len;
  memcpy(p.data, data, len);
  xQueueSend(txQueue, &p, 0);// drops if queue is full
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  txQueue = xQueueCreate(10, sizeof(Packet));

  // Start LoRa first so it's ready before any packets arrive
  SPI.begin(7, 8, 9, LORA_NSS);
    // Configure LoRa settings
  ConfigLoRa_t loraConfig;

  loraConfig.frequency = 868100000UL;  // 868.1 MHz (Hz)
  loraConfig.bandwidth = 125000;       // 125 kHz
  loraConfig.spreadingFactor = 9;
  loraConfig.codingRate = 7;           // 4/7
  loraConfig.power = 10;               // 10 dBm
  loraConfig.preambleLength = 8;
  radio.tcxoVoltage = RadioLibTCXOVoltage_t::Voltage1V6;
  loraConfig.syncWord = RADIOLIB_SX126X_SYNC_WORD_PRIVATE;

  // Initialise the radio
  int state = radio.begin(loraConfig);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.print("LoRa init failed. Code: ");
    Serial.println(state);
    while (true) delay(1000);
  }

  WiFi.mode(WIFI_STA);
  delay(100);
  Serial.print("XIAO MAC Address: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed");
    while (true) delay(1000);
  }
  esp_now_register_recv_cb(onReceive);

  Serial.println("Bridge ready!");
}

void loop() {
  Packet p;
  if (xQueueReceive(txQueue, &p, portMAX_DELAY) == pdTRUE) {
    int state = radio.transmit(p.data, p.len);
    if (state == RADIOLIB_ERR_NONE) {
      Serial.printf("Forwarded type %u over LoRa\n", p.data[0]);
    } else {
      Serial.printf("LoRa transmit failed. Code: %d\n", state);
    }
  }
}