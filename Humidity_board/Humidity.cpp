#include "Humidity.hpp"

void Read_Humidity(){

  delay(200);

  float Humidity = dht.readHumidity();
  float Temp = dht.readTemperature();

  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("Failed to read sensor");
    return;
  }

}