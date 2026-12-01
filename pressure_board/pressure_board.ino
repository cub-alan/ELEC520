
#include <Wire.h>
#include <Adafruit_BMP085.h>
#include <esp_now.h>
#include <WiFi.h>
//E0:72:A1:F9:FE:80
uint8_t broadcastAddress[] = {0xE0, 0x72, 0xA1, 0xF9, 0xFE, 0x80};

enum PacketType : uint8_t { Pressure = 1, Humidity = 2, Light = 3 };

typedef struct __attribute__((packed)) {
  uint8_t type;
  float   temp_p;
  int32_t pres;
  float   alt;
  float   sea_pres;
  float   real_alt;
} Pressure_Data;

Pressure_Data myData;

esp_now_peer_info_t peerInfo;


#define seaLevelPressure_hPa 1005.0

Adafruit_BMP085 bmp;

void OnDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
  Serial.print("\r\nLast Packet Send Status:\t");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
}

void setup() {
  Serial.begin(115200);

  WiFi.mode(WIFI_STA);
  delay(100);

  Serial.print("ESP32 MAC Address: ");
  Serial.println(WiFi.macAddress());
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  esp_now_register_send_cb(OnDataSent);
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  
  // Add peer        
  if (esp_now_add_peer(&peerInfo) != ESP_OK){
    Serial.println("Failed to add peer");
    return;
  }

   if (!bmp.begin(BMP085_ULTRAHIGHRES, &Wire)) {
    Serial.println("Could not find BMP085 sensor!");
    while (1) {
      delay(10);
    }
  }

  // ESP32-WROOM I2C pins
  Wire.begin(21, 22);
  Wire.setClock(100000);
  delay(100);

  Serial.println("BMP085 sensor detected!");
}

void loop() {
  
  // Read sensor values
  myData.type     = Pressure;
  myData.temp_p   = bmp.readTemperature();
  myData.pres     = bmp.readPressure();
  myData.alt      = bmp.readAltitude();
  myData.sea_pres = bmp.readSealevelPressure();
  myData.real_alt = bmp.readAltitude(seaLevelPressure_hPa * 100);
  // Print sensor values
  Serial.print("Temperature = ");
  Serial.print(myData.temp_p);
  Serial.println(" *C");

  Serial.print("Pressure = ");
  Serial.print(myData.pres);
  Serial.println(" Pa");

  Serial.print("Altitude = ");
  Serial.print(myData.alt);
  Serial.println(" meters");

  Serial.print("Pressure at sea level = ");
  Serial.print(myData.sea_pres);
  Serial.println(" Pa");

  Serial.print("Real altitude = ");
  Serial.print(myData.real_alt);
  Serial.println(" meters");

  Serial.println();

  // Transmit data using ESP-NOW
  esp_err_t result = esp_now_send(
    broadcastAddress,
    (uint8_t *)&myData,
    sizeof(myData)
  );

  if (result == ESP_OK) {
    Serial.println("Data sent successfully");
  }
  else {
    Serial.println("Error sending data");
  }

  delay(500);
}
