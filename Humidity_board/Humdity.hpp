#ifndef HUMIDITY_HPP
#define HUMIDITY_HPP

#include <DHT.h>
#include "Arduino.h"

#define Humidity_pin 23
#define DHT_Sens DHT11 

DHT dht(DHTPIN, DHTTYPE);

void Read_Humidity();

float Humidity;
float Temp;

#endif