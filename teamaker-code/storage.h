#ifndef STORAGE_H
#define STORAGE_H

#include <Arduino.h>
#include "motor.h"
#include "DHT.h"

class storageCell{
public:
  stepperMotor storageMotor;
  DHT tempHumiditySensor;

  storageCell(stepperMotor _storageMotor, int _tempHumidityPin);

  float get_temperature();

  float get_humidity();

  void rotate_motor(int steps);
};

#endif