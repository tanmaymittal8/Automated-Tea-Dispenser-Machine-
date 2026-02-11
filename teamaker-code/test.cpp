#include "tests.h"

void control_subsystem_test_1(float temp1, float humidity1, float temp2, float humidity2, float temp3, float humidity3){
    Serial.println("Time Since Starting Readings (sec): " + String(millis() / 1000));
    Serial.println("Sensor 1 Readings:");
    Serial.println("Temperature (F): " + String(temp1));
    Serial.println("Humidity (%): " + String(humidity1));
    Serial.println("Sensor 2 Readings:");
    Serial.println("Temperature (F): " + String(temp2));
    Serial.println("Humidity (%): " + String(humidity2));
    Serial.println("Sensor 3 Readings:");
    Serial.println("Temperature (F): " + String(temp3));
    Serial.println("Humidity (%): " + String(humidity3));
    delay(5000);
}