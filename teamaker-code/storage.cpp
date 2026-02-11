#include "HardwareSerial.h"
#include "storage.h"
#define DHTTYPE DHT11

storageCell::storageCell(stepperMotor _storageMotor, int _tempHumidityPin)
                            : storageMotor(_storageMotor), tempHumiditySensor(_tempHumidityPin, DHTTYPE){
  Serial.println("New storage motor initialized!");
  tempHumiditySensor.begin();
  Serial.println("New temperature/humidity sensor initialized!");
}

float storageCell::get_temperature(){
  return tempHumiditySensor.readTemperature(true);
}

float storageCell::get_humidity(){
  return tempHumiditySensor.readHumidity();
}

void storageCell::rotate_motor(int steps){
  storageMotor.stepClockwise(steps);
}