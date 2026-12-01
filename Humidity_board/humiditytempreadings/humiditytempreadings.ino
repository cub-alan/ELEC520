
#include <DHT11.h>
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>

// Receiving ESP32 MAC address
uint8_t broadcastAddress[] = {
  0xE0, 0x72, 0xA1, 0xF9, 0xFE, 0x80
};

// Packet types
enum PacketType : uint8_t {
  Pressure = 1,
  Humidity = 2,
  Light = 3
};

// Humidity sensor data structure
typedef struct __attribute__((packed)) {
  uint8_t type;
  float temp_h;
  float humidity;
} Humidity_Data;

Humidity_Data myData;

esp_now_peer_info_t peerInfo;

// DHT11 sensor on GPIO 23
DHT11 dht11(23);

// ESP-NOW send callback
void OnDataSent(const wifi_tx_info_t *tx_info,
                esp_now_send_status_t status) {

  Serial.print("\r\nLast Packet Send Status:\t");

  Serial.println(
    status == ESP_NOW_SEND_SUCCESS ?
    "Delivery Success" : "Delivery Fail"
  );
}

void setup() {

  Serial.begin(115200);

  // Initialise WiFi
  WiFi.mode(WIFI_STA);
  delay(100);

  Serial.print("ESP32 MAC Address: ");
  Serial.println(WiFi.macAddress());

  // Initialise ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Register send callback
  esp_now_register_send_cb(OnDataSent);

  // Configure receiving ESP32
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);

  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  // Add ESP-NOW peer
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add peer");
    return;
  }

  Serial.println("ESP-NOW initialized successfully!");
  Serial.println("DHT11 sensor ready!");
}

void loop() {

  int temperature = 0;
  int humidity = 0;

  // Read DHT11 sensor
  int result = dht11.readTemperatureHumidity(
    temperature, humidity
  );

  if (result == 0) {

    // Store sensor readings in data structure
    myData.type = Humidity;
    myData.temp_h = temperature;
    myData.humidity = humidity;

    // Print temperature
    Serial.print("Temperature: ");
    Serial.print(myData.temp_h);
    Serial.println(" C");

    // Print humidity
    Serial.print("Humidity: ");
    Serial.print(myData.humidity);
    Serial.println(" %");

    // Send data using ESP-NOW
    esp_err_t sendResult = esp_now_send(
      broadcastAddress,
      (uint8_t *)&myData,
      sizeof(myData)
    );

    if (sendResult == ESP_OK) {
      Serial.println("Data sent successfully");
    }
    else {
      Serial.println("Error sending data");
    }

  }
  else {

    Serial.print("DHT11 Error: ");
    Serial.println(DHT11::getErrorString(result));

  }

  Serial.println();

  delay(2000);
}
