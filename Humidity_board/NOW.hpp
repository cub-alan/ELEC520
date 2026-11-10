#ifndef NOW_HPP
#define NOW_HPP

#include "WiFi.h"
#include <esp_now.h>
#include"Humidity.hpp"

uint8_t Reciever[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  typedef struct Data_Send {
  float Humidity
  float Temp;
} Data_Send;

Data_Send MyData;

esp_now_peer_info_t peerInfo;

void WIFI_Setup();
void Send_data();

#endif 