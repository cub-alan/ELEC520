#include <DHT11.h>

DHT11 dht11(23);

void setup() {
    Serial.begin(9600);
}

void loop() {
    int temperature = 0;
    int humidity = 0;

    int result = dht11.readTemperatureHumidity(
        temperature, humidity
    );

    if (result == 0) {
        Serial.print("Temperature: ");
        Serial.print(temperature);
        Serial.println(" C");

        Serial.print("Humidity: ");
        Serial.print(humidity);
        Serial.println(" %");
    }
    else {
        Serial.print("Error: ");
        Serial.println(DHT11::getErrorString(result));
    }

    delay(2000);
}