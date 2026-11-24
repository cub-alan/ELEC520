
#include <esp_now.h>
#include <WiFi.h>
#include <SPI.h>
#include <RadioLib.h>


typedef struct struct_message {
  float temp;
  int pres;
  float alt;
  float sea_pres;
  float real_alt;
} struct_message;

struct_message receivedData;

#define LORA_NSS  41
#define LORA_DIO1 39
#define LORA_RST  42
#define LORA_BUSY 40

SX1262 radio = new Module(
  LORA_NSS,
  LORA_DIO1,
  LORA_RST,
  LORA_BUSY
);

void OnDataRecv(const esp_now_recv_info_t *info,const uint8_t *incomingData,int len) {

  // Check received data size
  if (len != sizeof(receivedData)) {
    Serial.println("Incorrect data size received");
    return;
  }

  // Copy received data into structure
  memcpy(&receivedData, incomingData, sizeof(receivedData));

  Serial.println("ESP-NOW data received!");

  Serial.print("Temperature: ");
  Serial.println(receivedData.temp);

  Serial.print("Pressure: ");
  Serial.println(receivedData.pres);

  Serial.print("Altitude: ");
  Serial.println(receivedData.alt);

  Serial.print("Sea Level Pressure: ");
  Serial.println(receivedData.sea_pres);

  Serial.print("Real Altitude: ");
  Serial.println(receivedData.real_alt);


  int state = radio.transmit(
    (uint8_t *)&receivedData,
    sizeof(receivedData)
  );

  if (state == RADIOLIB_ERR_NONE) {
    Serial.println("LoRa transmission successful!");
  }
  else {
    Serial.print("LoRa transmission failed. Code: ");
    Serial.println(state);
  }
}

void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println("Starting ESP-NOW to LoRa bridge");

  // Initialise WiFi for ESP-NOW
  WiFi.mode(WIFI_STA);
  delay(100);

  Serial.print("XIAO MAC Address: ");
  Serial.println(WiFi.macAddress());

  // Initialise ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW initialisation failed");
    while (true) delay(1000);
  }

  esp_now_register_recv_cb(OnDataRecv);

  Serial.println("ESP-NOW ready!");


  SPI.begin(7, 8, 9, LORA_NSS);

  Serial.println("Initialising LoRa...");

  ConfigLoRa_t config;
  config.frequency = 868.0;

  int state = radio.begin(config);

  if (state == RADIOLIB_ERR_NONE) {
    Serial.println("LoRa initialised successfully!");
  }
  else {
    Serial.print("LoRa initialisation failed. Code: ");
    Serial.println(state);

    while (true) delay(1000);
  }

  Serial.println("Bridge ready!");
}

void loop() {

}
