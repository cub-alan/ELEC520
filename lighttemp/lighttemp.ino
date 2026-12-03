
#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <esp_now.h>
#include <WiFi.h>

// ADS1115
Adafruit_ADS1115 ads;

#define SDA_PIN 13
#define SCL_PIN 14

// ESP-NOW receiver MAC address
uint8_t receiverAddress[] = {
  0xE0, 0x72, 0xA1, 0xF9, 0xFE, 0x80
};

// Packet types
enum PacketType : uint8_t {
  Pressure = 1,
  Humidity = 2,
  Light = 3
};

// Data structure matching the LoRa bridge
typedef struct __attribute__((packed)) {
  uint8_t type;
  float temp_l;
  float light;
} Light_Data;

Light_Data sensorData;

// Thermistor settings
const float SERIES_RESISTOR = 10000.0;
const float NOMINAL_RESISTANCE = 10000.0;
const float NOMINAL_TEMPERATURE = 25.0;
const float BETA = 3950.0; // Check thermistor datasheet
const float ADC_SUPPLY = 3.3;

// ESP-NOW send callback
void OnDataSent(const wifi_tx_info_t *tx_info,
                esp_now_send_status_t status) {

  Serial.print("ESP-NOW send: ");

  if (status == ESP_NOW_SEND_SUCCESS) {
    Serial.println("Success");
  } else {
    Serial.println("Failed");
  }
}

// Calculate thermistor temperature
float calculateTemperature(float voltage) {

  if (voltage <= 0.001 || voltage >= ADC_SUPPLY - 0.001) {
    return NAN;
  }

  // Wiring: 3.3V -> 10k resistor -> A1 -> NTC -> GND
  float resistance =
    SERIES_RESISTOR * voltage / (ADC_SUPPLY - voltage);

  float steinhart;
  steinhart = resistance / NOMINAL_RESISTANCE;
  steinhart = log(steinhart);
  steinhart /= BETA;
  steinhart += 1.0 / (NOMINAL_TEMPERATURE + 273.15);
  steinhart = 1.0 / steinhart;

  return steinhart - 273.15;
}

void setup() {

  Serial.begin(115200);
  delay(1000);

  Serial.println("ESP32-CAM Sensor Transmitter");

  // Start I2C
  Wire.begin(SDA_PIN, SCL_PIN);

  // Start ADS1115
  if (!ads.begin(0x48)) {
    Serial.println("ADS1115 not detected!");
    while (true) delay(1000);
  }

  ads.setGain(GAIN_ONE);

  Serial.println("ADS1115 connected!");

  // Start Wi-Fi in station mode for ESP-NOW
  WiFi.mode(WIFI_STA);

  Serial.print("ESP32-CAM MAC: ");
  Serial.println(WiFi.macAddress());

  // Initialise ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW initialisation failed!");
    while (true) delay(1000);
  }

  esp_now_register_send_cb(OnDataSent);

  // Register receiver
  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, receiverAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add ESP-NOW receiver!");
    while (true) delay(1000);
  }

  Serial.println("ESP-NOW transmitter ready!");
}

void loop() {

  // Read ADS1115
  int16_t thermistorRaw = ads.readADC_SingleEnded(1);
  int16_t ldrRaw = ads.readADC_SingleEnded(2);

  float thermistorVoltage = ads.computeVolts(thermistorRaw);
  float ldrVoltage = ads.computeVolts(ldrRaw);

  // Calculate temperature
  float temperature =
    calculateTemperature(thermistorVoltage);

  // Use LDR voltage as light measurement for now
  float lightValue = ldrVoltage;

  // Fill packet
  sensorData.type = Light;
  sensorData.temp_l = temperature;
  sensorData.light = lightValue;

  // Print readings
  Serial.println("----------------------");

  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" C");

  Serial.print("Light voltage: ");
  Serial.print(lightValue);
  Serial.println(" V");

  // Send packet
  esp_err_t result = esp_now_send(
    receiverAddress,
    (uint8_t *)&sensorData,
    sizeof(sensorData)
  );

  if (result == ESP_OK) {
    Serial.println("Packet queued for sending");
  } else {
    Serial.print("ESP-NOW error: ");
    Serial.println(result);
  }

  delay(2000);
}
