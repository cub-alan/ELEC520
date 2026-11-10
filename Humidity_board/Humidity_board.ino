
#include "NOW.hpp"

void setup() {
  serial.begin(9600);
  dht.begin();
  WIFI_Setup();
}

void loop() {
  
  Read_Humidity();
  Send_data();

}
