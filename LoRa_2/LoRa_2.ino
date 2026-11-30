
#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include <math.h>
#include <string.h>

enum PacketType : uint8_t {
  Pressure = 1,
  Humidity = 2,
  Light = 3
};

typedef struct __attribute__((packed)) {
  uint8_t type;
  float   temp_p;
  int32_t pres;
  float   alt;
  float   sea_pres;
  float   real_alt;
} Pressure_Data;

typedef struct __attribute__((packed)) {
  uint8_t type;
  float   temp_h;
  float   humidity;
} Humidity_Data;

typedef struct __attribute__((packed)) {
  uint8_t type;
  float   temp_l;
  float   light;
} Light_Data;

#define LORA_NSS  41
#define LORA_DIO1 39
#define LORA_RST  42
#define LORA_BUSY 40

// Initialise SX1262
SX1262 radio = new Module(
  LORA_NSS,
  LORA_DIO1,
  LORA_RST,
  LORA_BUSY
);
constexpr size_t MAX_PKT = 32;

volatile bool rxFlag = false;

void IRAM_ATTR onPacket() {
  rxFlag = true;
}

void printFloat(float v, int decimals) {

  if (isnan(v) || isinf(v)) {
    Serial.print("null");
  }
  else {
    Serial.print(v, decimals);
  }

}

void startJson(const char *board, float rssi, float snr) {
  Serial.print("{\"board\":\"");
  Serial.print(board);

  Serial.print("\",\"rssi\":");
  printFloat(rssi, 1);

  Serial.print(",\"snr\":");
  printFloat(snr, 1);

  Serial.print(",\"data\":{");
}

void endJson() {
  Serial.println("}}");
}

void handlePacket(
  const uint8_t *buf,
  size_t len,
  float rssi,
  float snr
) {

  if (len < 1) {
    Serial.println("# Empty packet");
    return;
  }

  switch (buf[0]) {
    case Pressure: {
      if (len != sizeof(Pressure_Data)) {
        Serial.println("# Invalid pressure packet length");
        return;
      }
      Pressure_Data d;
      memcpy(&d, buf, sizeof(d));

      startJson("pressure", rssi, snr);

      Serial.print("\"temperature\":");
      printFloat(d.temp_p, 2);

      Serial.print(",\"pressure\":");
      Serial.print(d.pres);

      Serial.print(",\"altitude\":");
      printFloat(d.alt, 2);

      Serial.print(",\"sea_level_pressure\":");
      printFloat(d.sea_pres, 2);

      Serial.print(",\"real_altitude\":");
      printFloat(d.real_alt, 2);

      endJson();
      return;
    }

    case Humidity: {
      if (len != sizeof(Humidity_Data)) {
        Serial.println("# Invalid humidity packet length");
        return;
      }
      Humidity_Data d;
      memcpy(&d, buf, sizeof(d));

      startJson("humidity", rssi, snr);

      Serial.print("\"temperature\":");
      printFloat(d.temp_h, 2);

      Serial.print(",\"humidity\":");
      printFloat(d.humidity, 2);

      endJson();
      return;
    }

    case Light: {
      if (len != sizeof(Light_Data)) {
        Serial.println("# Invalid light packet length");
        return;
      }
      Light_Data d;
      memcpy(&d, buf, sizeof(d));

      startJson("light", rssi, snr);

      Serial.print("\"temperature\":");
      printFloat(d.temp_l, 2);

      Serial.print(",\"light\":");
      printFloat(d.light, 2);

      endJson();
      return;
    }
    default:
      Serial.println("# Unknown packet type");
      return;
  }
}

void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("Starting LoRa receiver");

  SPI.begin(7, 8, 9, LORA_NSS);

  radio.tcxoVoltage = RadioLibTCXOVoltage_t::Voltage1V6;

  ConfigLoRa_t loraConfig;

  loraConfig.frequency = 868100000UL;  // 868.1 MHz
  loraConfig.bandwidth = 125000UL;     // 125 kHz
  loraConfig.spreadingFactor = 9;
  loraConfig.codingRate = 7;           // 4/7
  loraConfig.syncWord = RADIOLIB_SX126X_SYNC_WORD_PRIVATE;
  loraConfig.power = 10;               // 10 dBm
  loraConfig.preambleLength = 8;

  int state = radio.begin(loraConfig);

  if (state != RADIOLIB_ERR_NONE) {

    Serial.print("LoRa init failed. Code: ");
    Serial.println(state);

    while (true) {
      delay(1000);
    }
  }
  Serial.println("LoRa initialised successfully");

  radio.setIrqAction(onPacket);

  state = radio.startReceive();

  if (state != RADIOLIB_ERR_NONE) {

    Serial.print("startReceive failed. Code: ");
    Serial.println(state);

    while (true) {
      delay(1000);
    }

  }

  Serial.println("Receiver ready");

}

void loop() {

  // Check whether a packet has arrived
  if (!rxFlag) {
    return;
  }

  // Reset interrupt flag
  rxFlag = false;

  size_t len = radio.getPacketLength();

  if (len == 0 || len > MAX_PKT) {

    Serial.println("Packet length out of range");

    radio.startReceive();

    return;
  }

  uint8_t buf[MAX_PKT];

  int state = radio.readData(buf, len);

  if (state == RADIOLIB_ERR_NONE) {

    float rssi = radio.getRSSI();
    float snr = radio.getSNR();

    handlePacket(buf, len, rssi, snr);

  }

  else if (state == RADIOLIB_ERR_CRC_MISMATCH) {

    Serial.println("CRC error, packet dropped");

  }

  else {

    Serial.print("Read data failed. Code: ");
    Serial.println(state);

  }

  state = radio.startReceive();

  if (state != RADIOLIB_ERR_NONE) {

    Serial.print("Failed to restart receiver. Code: ");
    Serial.println(state);

  }
}