#include "DHT.h"
#include <esp_eap_client.h>
#include <esp_wifi.h>
#include "htmlHelpers.h"
#include "HX711.h"
#include "motor.h"
#include "soc/rtc.h"
#include "storage.h"
#include "tests.h"
#include <WiFi.h>

/* Wifi credentials and server information */
const char* ssid = "username";
const char* password = "password";

// Set web server port number to 80
WiFiServer server(80);

// Variable to store the HTTP request
String header;

/* Time information for handling HTML requests */
// Current time
unsigned long currentTime = millis();
// Previous time
unsigned long previousTime = 0; 
// Define timeout time (ms)
const long timeoutTime = 2000;

/* State variables for motors and dispensing amounts */
bool motor1SpinsRequested = false;
int motor1Spins = 0;
bool motor2SpinsRequested = false;
int motor2Spins = 0;
bool motor3SpinsRequested = false;
int motor3Spins = 0;

/* Motor pins and steps per revolution initialization */
const int stepsPerRevolution = 2048;
const std::vector<int> motor1_enable = {32, 33, 25, 26};
const std::vector<int> motor2_enable = {4, 23, 22, 21};
const std::vector<int> motor3_enable = {27, 14, 12, 13};
stepperMotor _motor1(motor1_enable[0], motor1_enable[1], motor1_enable[2], motor1_enable[3], stepsPerRevolution);
stepperMotor _motor2(motor2_enable[0], motor2_enable[1], motor2_enable[2], motor2_enable[3], stepsPerRevolution);
stepperMotor _motor3(motor3_enable[0], motor3_enable[1], motor3_enable[2], motor3_enable[3], stepsPerRevolution);

/* Temperature/humidity sensor pins */
#define storageCell1DHTPin 17 
#define storageCell2DHTPin 16
#define storageCell3DHTPin 15 

/* IR sensor pins */
#define IRSensor1 36
#define IRSensor2 39
#define IRSensor3 34

/* Low level, temperature, humidity LED */
#define warningLED 5

int sensorState1 = 0, lastState1 = 0;
bool storageCell1LevelsLow = false;
int sensorState2 = 0, lastState2 = 0;
bool storageCell2LevelsLow = false;
int sensorState3 = 0, lastState3 = 0;
bool storageCell3LevelsLow = false;

/* Load sensor pins */
const int loadSensorDoutPin = 19; // choose pins
const int loadSensorSckPin = 18; // choose pins
float currentLoadSensorReading = 0;

/* Top-level tea maker class */
class teaMaker{
public:
  // individual storage cells to house motors, temperature/humidity sensor, and breakbeam sensor
  storageCell storage_cell1;
  storageCell storage_cell2;
  storageCell storage_cell3;
  float cell1TemperatureUpperLimit;
  float cell1TemperatureLowerLimit;
  float cell1HumidityUpperLimit;
  float cell1HumidityLowerLimit;
  float cell2TemperatureUpperLimit;
  float cell2TemperatureLowerLimit;
  float cell2HumidityUpperLimit;
  float cell2HumidityLowerLimit;
  float cell3TemperatureUpperLimit;
  float cell3TemperatureLowerLimit;
  float cell3HumidityUpperLimit;
  float cell3HumidityLowerLimit;

  // variables for processing a dispensing request
  bool dispenseRequested;
  bool storageCell1DispenseComplete;
  bool storageCell2DispenseComplete;
  bool storageCell3DispenseComplete;
  bool storageCell1GrindComplete;
  bool storageCell2GrindComplete;
  bool storageCell3GrindComplete;

  // variables to display previous dispensing cycle (amount requested and dispensed)
  float storageCell1LastAmountDispensed;
  float storageCell2LastAmountDispensed;
  float storageCell3LastAmountDispensed;
  float storageCell1LastAmountRequested;
  float storageCell2LastAmountRequested;
  float storageCell3LastAmountRequested;

  // variables to track amount of tea dispensed throughout dispensing cycle
  std::vector<float> dispensingAmountValues;
  float totalAmountDispensed;
  float tareWeight;

  // variables for load sensor
  HX711 loadcell;

  // Default constructor
  teaMaker(stepperMotor motor1, stepperMotor motor2, stepperMotor motor3, int tempHumidityPin1, int tempHumidityPin2, int tempHumidityPin3)
            : storage_cell1(motor1, tempHumidityPin1), 
              storage_cell2(motor2, tempHumidityPin2), 
              storage_cell3(motor3, tempHumidityPin3),
              dispenseRequested(false),
              storageCell1DispenseComplete(false),
              storageCell2DispenseComplete(false),
              storageCell3DispenseComplete(false),
              storageCell1GrindComplete(false),
              storageCell2GrindComplete(false),
              storageCell3GrindComplete(false),
              storageCell1LastAmountRequested(0),
              storageCell2LastAmountRequested(0),
              storageCell3LastAmountRequested(0),
              storageCell1LastAmountDispensed(0),
              storageCell2LastAmountDispensed(0),
              storageCell3LastAmountDispensed(0),
              dispensingAmountValues(3,0), 
              totalAmountDispensed(0),
              tareWeight(0){
    cell1TemperatureUpperLimit = 80;
    cell1TemperatureLowerLimit = 60;
    cell1HumidityUpperLimit = 70;
    cell1HumidityLowerLimit = 20;
    cell2TemperatureUpperLimit = 80;
    cell2TemperatureLowerLimit = 60;
    cell2HumidityUpperLimit = 70;
    cell2HumidityLowerLimit = 20;
    cell3TemperatureUpperLimit = 80;
    cell3TemperatureLowerLimit = 60;
    cell3HumidityUpperLimit = 70;
    cell3HumidityLowerLimit = 20;
    Serial.println("Creating new tea maker!");
  }

  // Sets up load sensor to receive readings
  void setupLoadSensor(int loadSensorDoutPin, int loadSensorSckPin){
    loadcell.begin(loadSensorDoutPin, loadSensorSckPin);
    loadcell.set_gain(128);
    loadcell.set_scale(-66789/171);//calibration factor
    loadcell.tare();
  }

  float getCurrentWeight(){
    Serial.println("New load cell reading requested!");
    delay(500);
    Serial.println("ADC readings (tare):");
    Serial.print("Single reading:\t");
    float singleReading = -1*loadcell.get_units();
    Serial.print(singleReading, 5);
    delay(500);
    float averageReading = -1*loadcell.get_units(10);
    Serial.print("\t| Average reading:\t");
    Serial.println(averageReading, 5);
    if ((float)(averageReading) < 0) {return float(0);}
    else {return (float)(averageReading);}//return the average of 5 readings
  }

  // Helper function to rotate individual motors a specified number of steps
  void rotate_storage_motor(int storageCellNumber, int steps){
    switch (storageCellNumber){
      case 1:
      {
        storage_cell1.rotate_motor(steps);
        break;
      }
      case 2:
      {
        storage_cell2.rotate_motor(steps);
        break;
      }
      case 3:
      {
        storage_cell3.rotate_motor(steps);
        break;
      }
      default:
        Serial.println("Invalid storage cell number!");
        break;
    }
  }

  // Determine wether or not a motor request still needs to be processed
  bool checkMotorRotationRequest(int motorNumber){
    switch (motorNumber){
      case 1:
      {
        return storage_cell1.storageMotor.motorRotationRequested;
      }
      case 2:
      {
        return storage_cell2.storageMotor.motorRotationRequested;
      }
      case 3:
      {
        return storage_cell3.storageMotor.motorRotationRequested;
      }
      default:
        Serial.println("Invalid motor number!");
        return false;
    }
  }

  // Set the motorRotationRequested variable
  void setMotorRotationRequest(bool setValue, int motorNumber){
    switch (motorNumber){
      case 1:
      {
        storage_cell1.storageMotor.motorRotationRequested = setValue;
        break;
      }
      case 2:
      {
        storage_cell2.storageMotor.motorRotationRequested = setValue;
        break;      
      }
      case 3:
      {
        storage_cell3.storageMotor.motorRotationRequested = setValue;
        break;      
      }
      default:
        Serial.println("Invalid motor number!");
        break;
    }
  }

  // Helper function to disable all motors when they are not in use
  void disableMotors(){
    storage_cell1.storageMotor.disableMotor();
    storage_cell2.storageMotor.disableMotor();
    storage_cell3.storageMotor.disableMotor();
  }

  // Helps calculate the percent error in the dispensed amount of tea leaves
  void calculatePercentError(int storageCellNumber){
    float percentError = 0;
    switch (storageCellNumber){
      case 1:
      {
        percentError = (totalAmountDispensed - dispensingAmountValues[0]) / dispensingAmountValues[0];
        Serial.println("Storage Cell #1 Results");
        Serial.printf("Requested amount: %f\n", dispensingAmountValues[0]);
        Serial.printf("Dispensed amount: %f\n", totalAmountDispensed);
        Serial.printf("Difference: %f\n", totalAmountDispensed - dispensingAmountValues[0]);
        Serial.printf("Percent error: %d\n", percentError*100, 3);
        break;
      }
      case 2:
      {
        percentError = (totalAmountDispensed - dispensingAmountValues[1]) / dispensingAmountValues[1];
        Serial.println("Storage Cell #2 Results");
        Serial.printf("Requested amount: %f\n", dispensingAmountValues[1]);
        Serial.printf("Dispensed amount: %f\n", totalAmountDispensed);
        Serial.printf("Difference: %f\n", totalAmountDispensed - dispensingAmountValues[1]);
        Serial.printf("Percent error: %d\n", percentError*100, 3);
        break;      
      }
      case 3:
      {
        percentError = (totalAmountDispensed - dispensingAmountValues[2]) / dispensingAmountValues[2];
        Serial.println("Storage Cell #3 Results");
        Serial.printf("Requested amount: %f\n", dispensingAmountValues[2]);
        Serial.printf("Dispensed amount: %f\n", totalAmountDispensed);
        Serial.printf("Difference: %f\n", totalAmountDispensed - dispensingAmountValues[2]);
        Serial.printf("Percent error: %d\n", percentError*100, 3);
        break;      
      }
      default:
        Serial.println("Invalid storage cell number!");
        break;
    }
  }

  // Helps dispense from a specified storage cell
  void dispenseFromStorageCell(int storageCellNumber){
    switch (storageCellNumber){
      case 1:
      {
        rotate_storage_motor(1, stepsPerRevolution);
        if ((storage_cell1.storageMotor.stepsRemaining < (stepsPerRevolution - (stepsPerRevolution / 4))) && !storageCell1GrindComplete){
          Serial.println("Reversing motor to crush up any stuck tea...");
          disableMotors();
          storage_cell1.storageMotor.stepCounterclockwise(stepsPerRevolution / 4);
          disableMotors();
          storage_cell1.storageMotor.stepsRemaining = stepsPerRevolution;
          storageCell1GrindComplete = true;
          Serial.println("Done reversing motor to crush up stuck tea!");
        }
        if (storage_cell1.storageMotor.stepsRemaining == -1){
          float previousWeight = totalAmountDispensed + tareWeight;
          float currentWeight = getCurrentWeight();
          if (currentWeight < previousWeight){
            currentWeight = previousWeight + 0.1;
          }
          float amountDispensed = currentWeight - totalAmountDispensed - tareWeight;
          totalAmountDispensed = currentWeight - tareWeight;
          Serial.print("currentWeight = ");
          Serial.println(currentWeight, 5);
          Serial.print("amountDispensed = ");
          Serial.print(currentWeight, 5);
          Serial.print(" - ");
          Serial.print(totalAmountDispensed, 5);
          Serial.print(" - ");
          Serial.println(tareWeight, 5);
          //if (totalAmountDispensed >= dispensingAmountValues[0]){
          if ( (totalAmountDispensed >= dispensingAmountValues[0]) || ((dispensingAmountValues[0] - totalAmountDispensed) <= 0.2)){
            Serial.println("Went over the requested amount for storage cell #1!");
            Serial.print("Amount dispensed from storage cell #1: ");
            Serial.println(amountDispensed, 5);
            storageCell1LastAmountDispensed = totalAmountDispensed;
            storageCell1DispenseComplete = true;
            calculatePercentError(1);
            tareWeight = getCurrentWeight();
            Serial.print("Total amount dispensed so far from storage cell #1: ");
            Serial.println(totalAmountDispensed, 5);
            totalAmountDispensed = 0;
            storageCell1GrindComplete = false;
          }
          else {
            Serial.printf("Amount dispensed from storage cell #1: ");
            Serial.println(amountDispensed, 5);
            Serial.print("Total amount dispensed so far from storage cell #1: ");
            Serial.println(totalAmountDispensed, 5);
            storageCell1GrindComplete = false;
          }
        }
        break;
      }
      case 2:
      {
        rotate_storage_motor(2, stepsPerRevolution);
        if ((storage_cell2.storageMotor.stepsRemaining < (stepsPerRevolution - (stepsPerRevolution / 4))) && !storageCell2GrindComplete){
          Serial.println("Reversing motor to crush up any stuck tea...");
          disableMotors();
          storage_cell2.storageMotor.stepCounterclockwise(stepsPerRevolution / 4);
          disableMotors();
          storage_cell2.storageMotor.stepsRemaining = stepsPerRevolution;
          storageCell2GrindComplete = true;
          Serial.println("Done reversing motor to crush up stuck tea!");
        }
        if (storage_cell2.storageMotor.stepsRemaining == -1){
          float previousWeight = totalAmountDispensed + tareWeight;
          float currentWeight = getCurrentWeight();
          if (currentWeight < previousWeight){
            currentWeight = previousWeight + 0.1;
          }
          float amountDispensed = currentWeight - totalAmountDispensed - tareWeight;
          totalAmountDispensed = currentWeight - tareWeight;
          Serial.print("currentWeight = ");
          Serial.println(currentWeight, 5);
          Serial.print("amountDispensed = ");
          Serial.print(currentWeight, 5);
          Serial.print(" - ");
          Serial.print(totalAmountDispensed, 5);
          Serial.print(" - ");
          Serial.println(tareWeight, 5);
          // if (totalAmountDispensed >= dispensingAmountValues[1]){
          if ( (totalAmountDispensed >= dispensingAmountValues[1]) || ((dispensingAmountValues[1] - totalAmountDispensed) <= 0.2)){
            Serial.println("Went over the requested amount for storage cell #2!");
            Serial.print("Amount dispensed from storage cell #2: ");
            Serial.println(amountDispensed, 5);
            storageCell2LastAmountDispensed = totalAmountDispensed;
            storageCell2DispenseComplete = true;
            calculatePercentError(2);
            tareWeight = getCurrentWeight();
            Serial.print("Total amount dispensed so far from storage cell #2: ");
            Serial.println(totalAmountDispensed, 5);
            totalAmountDispensed = 0;
            storageCell2GrindComplete = false;
          }
          else {
            Serial.printf("Amount dispensed from storage cell #2: ");
            Serial.println(amountDispensed, 5);
            Serial.print("Total amount dispensed so far from storage cell #2: ");
            Serial.println(totalAmountDispensed, 5);
            storageCell2GrindComplete = false;
          }
        }
        break;      
      }
      case 3:
      {
        rotate_storage_motor(3, stepsPerRevolution);
        if ((storage_cell3.storageMotor.stepsRemaining < (stepsPerRevolution - (stepsPerRevolution / 4))) && !storageCell3GrindComplete){
          Serial.println("Reversing motor to crush up any stuck tea...");
          disableMotors();
          storage_cell3.storageMotor.stepCounterclockwise(stepsPerRevolution / 4);
          disableMotors();
          storage_cell3.storageMotor.stepsRemaining = stepsPerRevolution;
          storageCell3GrindComplete = true;
          Serial.println("Done reversing motor to crush up stuck tea!");
        }
        if (storage_cell3.storageMotor.stepsRemaining == -1){
          float previousWeight = totalAmountDispensed + tareWeight;
          float currentWeight = getCurrentWeight();
          if (currentWeight < previousWeight){
            currentWeight = previousWeight + 0.1;
          }
          float amountDispensed = currentWeight - totalAmountDispensed - tareWeight;
          totalAmountDispensed = currentWeight - tareWeight;
          Serial.print("currentWeight = ");
          Serial.println(currentWeight, 5);
          Serial.print("amountDispensed = ");
          Serial.print(currentWeight, 5);
          Serial.print(" - ");
          Serial.print(totalAmountDispensed, 5);
          Serial.print(" - ");
          Serial.println(tareWeight, 5);
          // if (totalAmountDispensed >= dispensingAmountValues[1]){
          if ( (totalAmountDispensed >= dispensingAmountValues[2]) || ((dispensingAmountValues[2] - totalAmountDispensed) <= 0.2)){
            Serial.println("Went over the requested amount for storage cell #3!");
            Serial.print("Amount dispensed from storage cell #3: ");
            Serial.println(amountDispensed, 5);
            storageCell3LastAmountDispensed = totalAmountDispensed;
            storageCell3DispenseComplete = true;
            calculatePercentError(2);
            tareWeight = getCurrentWeight();
            Serial.print("Total amount dispensed so far from storage cell #3: ");
            Serial.println(totalAmountDispensed, 5);
            totalAmountDispensed = 0;
            storageCell3GrindComplete = false;
          }
          else {
            Serial.printf("Amount dispensed from storage cell #3: ");
            Serial.println(amountDispensed, 5);
            Serial.print("Total amount dispensed so far from storage cell #3: ");
            Serial.println(totalAmountDispensed, 5);
            storageCell3GrindComplete = false;
          }
        }
        break;      
      }
      default:
        Serial.println("Invalid storage cell number!");
        break;
    }
  }

  // Checks if the IR sensors show low tea levels
  bool checkTeaLevels(){
    // update IR sensor readings
    sensorState1 = digitalRead(IRSensor1);
    if(sensorState1){
      Serial.println("Storage cell #1 levels low!");
      storageCell1LevelsLow = true;
    }
    else {
      Serial.println("Storage cell #1 levels good!");
      storageCell1LevelsLow = false;
    }

    sensorState2 = digitalRead(IRSensor2);
    if(sensorState2){
      Serial.println("Storage cell #2 levels low!");
      storageCell2LevelsLow = true;
    }
    else{
      Serial.println("Storage cell #2 levels good!");
      storageCell2LevelsLow = false;
    }

    sensorState3 = digitalRead(IRSensor3);
    if(sensorState3){
      Serial.println("Storage cell #3 levels low!");
      storageCell3LevelsLow = true;
    }
    else{
      Serial.println("Storage cell #3 levels good!");
      storageCell3LevelsLow = false; 
    }

    if(storageCell1LevelsLow || storageCell2LevelsLow || storageCell3LevelsLow){
      digitalWrite(warningLED, HIGH);
      return true;
      }
    else{
      return false;
    }
  }

  // Checks the range for a specified sotarge cell (temperature or humidity)
  bool checkTemperatureHumidityRange(int storageCellNumber, String temp_or_humidity, String max_or_min, float reading) {
    // temp_or_humidity = 0 (check temp) and temp_or_humidity = 1 (check humidity)
    // max_or_min = 0 (check max) and max_or_min = 1 (check min)
    switch(storageCellNumber){
      case 1:
      {
        if (max_or_min == "max") {
          float limit = (temp_or_humidity == "temperature") ? cell1TemperatureUpperLimit : cell1HumidityUpperLimit;
          if (reading > limit) { 
            digitalWrite(warningLED, HIGH);
            Serial.printf("Storage cell #1 reading (%f) is over the maximum (%f)!\n", reading, limit);
            return true;
          }
          else {
            Serial.printf("Storage cell #1 reading (%f) is not over the maximum (%f)!\n", reading, limit);
            return false;
          }
        }
        else {
          float limit = (temp_or_humidity == "temperature") ? cell1TemperatureLowerLimit : cell1HumidityLowerLimit;
          if (reading < limit) { 
            digitalWrite(warningLED, HIGH);
            Serial.printf("Storage cell #1 reading (%f) is below the minimum (%f)!\n", reading, limit);
            return true;
          }
          else {
            Serial.printf("Storage cell #1 reading (%f) is not below the minimum (%f)!\n", reading, limit);
            return false;
          }
        }
        break;
      }
      case 2:
      {
        if (max_or_min == "max") {
          float limit = (temp_or_humidity == "temperature") ? cell2TemperatureUpperLimit : cell2HumidityUpperLimit;
          if (reading > limit) { 
            digitalWrite(warningLED, HIGH);
            Serial.printf("Storage cell #2 reading (%f) is over the maximum (%f)!\n", reading, limit);
            return true;
          }
          else {
            Serial.printf("Storage cell #2 reading (%f) is not over the maximum (%f)!\n", reading, limit);
            return false;
          }
        }
        else {
          float limit = (temp_or_humidity == "temperature") ? cell2TemperatureLowerLimit : cell2HumidityLowerLimit;
          if (reading < limit) { 
            digitalWrite(warningLED, HIGH);
            Serial.printf("Storage cell #2 reading (%f) is below the minimum (%f)!\n", reading, limit);
            return true;
          }
          else {
            Serial.printf("Storage cell #2 reading (%f) is not below the minimum (%f)!\n", reading, limit);
            return false;
          }
        }
        break;
      }
      case 3:
      {
        if (max_or_min == "max") {
          float limit = (temp_or_humidity == "temperature") ? cell3TemperatureUpperLimit : cell3HumidityUpperLimit;
          if (reading > limit) { 
            digitalWrite(warningLED, HIGH);
            Serial.printf("Storage cell #3 reading (%f) is over the maximum (%f)\n", reading, limit);
            return true;
          }
          else {
            Serial.printf("Storage cell #3 reading (%f) is not over the maximum (%f)\n", reading, limit);
            return false;
          }
        }
        else {
          float limit = (temp_or_humidity == "temperature") ? cell3TemperatureLowerLimit : cell3HumidityLowerLimit;
          if (reading < limit) { 
            digitalWrite(warningLED, HIGH);
            Serial.printf("Storage cell #3 reading (%f) is below the minimum (%f)!\n", reading, limit);
            return true;
          }
          else {
            Serial.printf("Storage cell #3 reading (%f) is not below the minimum (%f)!\n", reading, limit);
            return false;
          }
        }
        break;
      }
      default:
        Serial.println("Invalid storage cell number!");
        break;
    }
  }

  // Display limits for temperature and humidity levels
  void displayStorageLimitLevels(int storageCellNumber, String temp_or_humidity, float reading, WiFiClient client){
    if (checkTemperatureHumidityRange(storageCellNumber, temp_or_humidity, "max", reading)) {
      client.println("<i class=\"fa-solid fa-temperature-high\" style=\"color: #ff0000;\"></i>");
    }
    else if (checkTemperatureHumidityRange(storageCellNumber, temp_or_humidity, "min", reading)) {
      client.println("<i class=\"fa-solid fa-temperature-low\" style=\"color: #00e1ff;\"></i>");
    }
    else {
      client.println("<i class=\"fa-solid fa-temperature-half\" style=\"color: #00ff2a;\"></i>");
    }
  }

  // Display help information
  void displayHelpInfo(String message, WiFiClient client){
    client.println("<details style=\"display: inline-block; cursor: pointer;\">");
    client.println("<summary style=\"font-size: 14px; font-weight: bold; color: #007bff; border-radius: 50%; width: 18px; height: 18px; display: flex; align-items: center; justify-content: center; background-color: #e0e0e0; border: 1px solid #ccc; margin: 0;\">?</summary>");
    client.println("<div style=\"position: absolute; background: white; border: 1px solid #ccc; padding: 5px; width: 200px; box-shadow: 0px 4px 6px rgba(0,0,0,0.1); z-index: 10;\">");
    client.println("<p>" + message + "</p>");
    client.println("</div>");
    client.println("</details>");
    client.println("</span>");
  }

  // Control subsystem test #1
  void control_subsystem_test_1(){
    Serial.println("Time Since Starting Readings (sec): " + String(millis() / 1000));
    Serial.println("Sensor 1 Readings:");
    Serial.println("Temperature (F): " + String(storage_cell1.get_temperature()));
    Serial.println("Humidity (%): " + String(storage_cell1.get_humidity()));
    Serial.println("Sensor 2 Readings:");
    Serial.println("Temperature (F): " + String(storage_cell2.get_temperature()));
    Serial.println("Humidity (%): " + String(storage_cell2.get_humidity()));
    Serial.println("Sensor 3 Readings:");
    Serial.println("Temperature (F): " + String(storage_cell3.get_temperature()));
    Serial.println("Humidity (%): " + String(storage_cell3.get_humidity()));
    delay(5000);
  }
};

/* Tea-maker class object initiliazation*/
teaMaker new_tea_maker(_motor1, _motor2, _motor3, storageCell1DHTPin, storageCell2DHTPin, storageCell3DHTPin);

/* Temperature/humidity reading variables with initial values */
bool updateTemperatures = false;
unsigned long lastTempHumidityUpdateTime = 0;
String storageCell1Temp = String(new_tea_maker.storage_cell1.get_temperature());
String storageCell1Humidity = String(new_tea_maker.storage_cell1.get_humidity());
String storageCell2Temp = String(new_tea_maker.storage_cell2.get_temperature());
String storageCell2Humidity = String(new_tea_maker.storage_cell2.get_humidity());
String storageCell3Temp = String(new_tea_maker.storage_cell3.get_temperature());
String storageCell3Humidity = String(new_tea_maker.storage_cell3.get_humidity());

void setup() {
  Serial.begin(9600);
  // Serial.begin(115200);

  // Initially disable all motors
  new_tea_maker.disableMotors();

  // Connect to Wi-Fi network with SSID and password
  Serial.print("Connecting to ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  // Print local IP address and start web server
  Serial.println("");
  Serial.println("WiFi connected.");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
  server.begin();

  // // Get MAC address and chip ID of device
  // // WiFi.mode(WIFI_STA);
  // // esp_wifi_set_mac(ESP_IF_WIFI_STA, &masterCustomMac[0]);
  // delay(100);
  // Serial.print("MAC >> ");
  // Serial.println(WiFi.macAddress());
  // // Serial.println(WiFI.name())
  // uint32_t chipId = 0;
  // for (int i = 0; i < 17; i += 8) {
  //   chipId |= ((ESP.getEfuseMac() >> (40 - i)) & 0xFF) << i;
  // }
  // Serial.print("ESP32 Name (Chip ID): ");
  // Serial.println(chipId, HEX); // Outputs in hexadecimal format

  // IR sensor setup
  pinMode(IRSensor1, INPUT);
  pinMode(IRSensor2, INPUT);
  pinMode(IRSensor3, INPUT);

  // Define LED that will light up when level, temperature, or humidity readings fall outside range
  pinMode(warningLED, OUTPUT);

  // Load cell setup 
  new_tea_maker.setupLoadSensor(loadSensorDoutPin, loadSensorSckPin);
}

void loop(){
  WiFiClient client = server.available();   // Monitor incoming client connections

  //currentTime = millis();
  
  // Update temperature and humidity readings after 5 seconds
  if (currentTime - lastTempHumidityUpdateTime >= 5000){
    lastTempHumidityUpdateTime = currentTime;
    if (!std::isnan(new_tea_maker.storage_cell1.get_temperature())) {storageCell1Temp = String(new_tea_maker.storage_cell1.get_temperature());}
    if (!std::isnan(new_tea_maker.storage_cell1.get_humidity())) {storageCell1Humidity = String(new_tea_maker.storage_cell1.get_humidity());}
    if (!std::isnan(new_tea_maker.storage_cell2.get_temperature())) {storageCell2Temp = String(new_tea_maker.storage_cell2.get_temperature());}
    if (!std::isnan(new_tea_maker.storage_cell2.get_humidity())) {storageCell2Humidity = String(new_tea_maker.storage_cell2.get_humidity());}
    if (!std::isnan(new_tea_maker.storage_cell3.get_temperature())) {storageCell3Temp = String(new_tea_maker.storage_cell3.get_temperature());}
    if (!std::isnan(new_tea_maker.storage_cell3.get_humidity())) {storageCell3Humidity = String(new_tea_maker.storage_cell3.get_humidity());}

    // new_tea_maker.checkTeaLevels();
    // new_tea_maker.checkTemperatureHumidityRanges(storageCell1Temp.toFloat(), storageCell1Humidity.toFloat(), storageCell2Temp.toFloat(), storageCell2Humidity.toFloat(), 
    //                                               storageCell3Temp.toFloat(), storageCell3Humidity.toFloat());
  }
  if (client) {                             // If a new client connects,
    currentTime = millis();
    previousTime = currentTime;
    Serial.println("New Client.");          // print a message out in the serial port
    String currentLine = "";                // make a String to hold incoming data from the client
    String header = "";
    while (client.connected() && currentTime - previousTime <= timeoutTime) {  // loop while the client's connected
      currentTime = millis();
      if (client.available()) {             // if there's bytes to read from the client,
        char c = client.read();             // read a byte, then
        Serial.write(c);                    // print it out the serial monitor
        header += c;
        if (c == '\n') {                    // if the byte is a newline character
          // if the current line is blank, you got two newline characters in a row.
          // that's the end of the client HTTP request, so send a response:
          if (currentLine.length() == 0) {
            // HTTP headers always start with a response code (e.g. HTTP/1.1 200 OK)
            // and a content-type so the client knows what's coming, then a blank line:
            client.println("HTTP/1.1 200 OK");
            client.println("Content-type:text/html");
            client.println("Connection: close");
            client.println();

            /* Requests to spin individual motors */
            if (header.indexOf("GET /setStepsMotor1?") >= 0){
              Serial.println("Motor 1 Spin Request...");
              //motor1SpinsRequested = true;
              //new_tea_maker.storage_cell1.storageMotor.motorRotationRequested = true;
              new_tea_maker.setMotorRotationRequest(true, 1);
              motor1Spins = motorStepsRequestHandler(header, 1);
              Serial.println(motor1Spins);
            }
            else if (header.indexOf("GET /setStepsMotor2?") >= 0){
              Serial.println("Motor 2 Spin Request...");
              // motor2SpinsRequested = true;
              new_tea_maker.setMotorRotationRequest(true, 2);
              motor2Spins = motorStepsRequestHandler(header, 2);
              Serial.println(motor2Spins);
            }
            else if (header.indexOf("GET /setStepsMotor3?") >= 0){
              Serial.println("Motor 3 Spin Request...");
              // motor3SpinsRequested = true;
              new_tea_maker.setMotorRotationRequest(true, 3);
              motor3Spins = motorStepsRequestHandler(header, 3);
              Serial.println(motor3Spins);
            }

            /* Requests to stop individual motors */
            else if (header.indexOf("GET /stopMotor1") >= 0){
              Serial.println("Motor 1 Stop Request...");
              new_tea_maker.setMotorRotationRequest(false, 1);
              Serial.printf("Stopped Motor 1 after %d steps\n", new_tea_maker.storage_cell1.storageMotor.stepsRequested - new_tea_maker.storage_cell1.storageMotor.stepsRemaining);
              new_tea_maker.storage_cell1.storageMotor.stepsRemaining = -1;
              new_tea_maker.disableMotors();
              new_tea_maker.dispenseRequested = false;
            }
            else if (header.indexOf("GET /stopMotor2") >= 0){
              Serial.println("Motor 2 Stop Request...");
              new_tea_maker.setMotorRotationRequest(false, 2);
              Serial.printf("Stopped Motor 2 after %d steps\n", new_tea_maker.storage_cell2.storageMotor.stepsRequested - new_tea_maker.storage_cell2.storageMotor.stepsRemaining);
              new_tea_maker.storage_cell2.storageMotor.stepsRemaining = -1;
              new_tea_maker.disableMotors();
              new_tea_maker.dispenseRequested = false;
            }
            else if (header.indexOf("GET /stopMotor3") >= 0){
              Serial.println("Motor 3 Stop Request...");
              new_tea_maker.setMotorRotationRequest(false, 3);
              Serial.printf("Stopped Motor 3 after %d steps\n", new_tea_maker.storage_cell3.storageMotor.stepsRequested - new_tea_maker.storage_cell3.storageMotor.stepsRemaining);
              new_tea_maker.storage_cell3.storageMotor.stepsRemaining = -1;
              new_tea_maker.disableMotors();
              new_tea_maker.dispenseRequested = false;
            }

            /* Request to dispense a new tea blend */
            else if (header.indexOf("GET /setBlendValues?") >= 0) {
              Serial.println("New Blend Dispensing Requested!");
              new_tea_maker.dispenseRequested = true;
              new_tea_maker.dispensingAmountValues = setBlendValuesHandler(header);
              new_tea_maker.totalAmountDispensed = 0;
              new_tea_maker.tareWeight = new_tea_maker.getCurrentWeight(); // reaplce with a reading from the load sensor
              new_tea_maker.storageCell1LastAmountRequested = new_tea_maker.dispensingAmountValues[0];
              new_tea_maker.storageCell2LastAmountRequested = new_tea_maker.dispensingAmountValues[1];
              new_tea_maker.storageCell3LastAmountRequested = new_tea_maker.dispensingAmountValues[2];
              new_tea_maker.storageCell1LastAmountDispensed = 0;
              new_tea_maker.storageCell1LastAmountDispensed = 0;
              new_tea_maker.storageCell1LastAmountDispensed = 0;
            }

            else if (header.indexOf("GET /setBlendValuesDropdown?") >= 0) {
              Serial.println("New Blend Dispensing Requested!");
              new_tea_maker.dispenseRequested = true;
              new_tea_maker.dispensingAmountValues = setBlendValuesHandler(header);
              new_tea_maker.totalAmountDispensed = 0;
              new_tea_maker.tareWeight = new_tea_maker.getCurrentWeight(); // reaplce with a reading from the load sensor
              new_tea_maker.storageCell1LastAmountRequested = new_tea_maker.dispensingAmountValues[0];
              new_tea_maker.storageCell2LastAmountRequested = new_tea_maker.dispensingAmountValues[1];
              new_tea_maker.storageCell3LastAmountRequested = new_tea_maker.dispensingAmountValues[2];
              new_tea_maker.storageCell1LastAmountDispensed = 0;
              new_tea_maker.storageCell1LastAmountDispensed = 0;
              new_tea_maker.storageCell1LastAmountDispensed = 0;
            }

            /* Update temperature and humidity readings */
            else if (header.indexOf("GET /updateStorageReadings") >= 0) {
              Serial.println("Updating Storage Cell Readings!");
              // update temperature and humidity readings
              if (!std::isnan(new_tea_maker.storage_cell1.get_temperature())) {storageCell1Temp = String(new_tea_maker.storage_cell1.get_temperature());}
              if (!std::isnan(new_tea_maker.storage_cell1.get_humidity())) {storageCell1Humidity = String(new_tea_maker.storage_cell1.get_humidity());}
              if (!std::isnan(new_tea_maker.storage_cell2.get_temperature())) {storageCell2Temp = String(new_tea_maker.storage_cell2.get_temperature());}
              if (!std::isnan(new_tea_maker.storage_cell2.get_humidity())) {storageCell2Humidity = String(new_tea_maker.storage_cell2.get_humidity());}
              if (!std::isnan(new_tea_maker.storage_cell3.get_temperature())) {storageCell3Temp = String(new_tea_maker.storage_cell3.get_temperature());}
              if (!std::isnan(new_tea_maker.storage_cell3.get_humidity())) {storageCell3Humidity = String(new_tea_maker.storage_cell3.get_humidity());}
              
              if (!new_tea_maker.checkTemperatureHumidityRange(1, "temperature", "max", storageCell1Temp.toFloat()) && 
                  !new_tea_maker.checkTemperatureHumidityRange(1, "temperature", "min", storageCell1Temp.toFloat()) &&
                  !new_tea_maker.checkTemperatureHumidityRange(1, "humidity", "max", storageCell1Humidity.toFloat()) && 
                  !new_tea_maker.checkTemperatureHumidityRange(1, "humidity", "min", storageCell1Humidity.toFloat()) &&
                  !new_tea_maker.checkTemperatureHumidityRange(2, "temperature", "max", storageCell2Temp.toFloat()) && 
                  !new_tea_maker.checkTemperatureHumidityRange(2, "temperature", "min", storageCell2Temp.toFloat()) &&
                  !new_tea_maker.checkTemperatureHumidityRange(2, "humidity", "max", storageCell2Humidity.toFloat()) && 
                  !new_tea_maker.checkTemperatureHumidityRange(2, "humidity", "min", storageCell2Humidity.toFloat()) &&
                  !new_tea_maker.checkTemperatureHumidityRange(3, "temperature", "max", storageCell3Temp.toFloat()) && 
                  !new_tea_maker.checkTemperatureHumidityRange(3, "temperature", "min", storageCell3Temp.toFloat()) &&
                  !new_tea_maker.checkTemperatureHumidityRange(3, "humidity", "max", storageCell3Humidity.toFloat()) && 
                  !new_tea_maker.checkTemperatureHumidityRange(3, "humidity", "min", storageCell3Humidity.toFloat()) &&
                  !new_tea_maker.checkTeaLevels()) {
                    digitalWrite(warningLED, LOW);
                  }
              new_tea_maker.checkTeaLevels();
            }

            /* Update max/min limits for temperature/humidity readings for specified storage cells */
            else if (header.indexOf("GET /setCellRange?") >= 0) {
              Serial.println("Updating Storage Cell Max/Min Temperature/Humidity!");
              storageCellLimit updatedCellInfo;
              setStorageCellRangeHandler(header, &updatedCellInfo);
              float currentStorageCellReading = 0;
              if (updatedCellInfo.storageCellNumber == 1){
                if (updatedCellInfo.storageCellParameter == "temperature") {
                  currentStorageCellReading = storageCell1Temp.toFloat();
                  if (updatedCellInfo.limitType == "max") {
                  new_tea_maker.cell1TemperatureUpperLimit = updatedCellInfo.limitValue;
                  }
                  else {
                  new_tea_maker.cell1TemperatureLowerLimit = updatedCellInfo.limitValue;
                  }
                }
                else {
                  currentStorageCellReading = storageCell1Humidity.toFloat();
                  if (updatedCellInfo.limitType == "max") {
                  new_tea_maker.cell1HumidityUpperLimit = updatedCellInfo.limitValue;
                  }
                  else {
                  new_tea_maker.cell1HumidityLowerLimit = updatedCellInfo.limitValue;
                  }
                }
              }
              else if (updatedCellInfo.storageCellNumber == 2){
                if (updatedCellInfo.storageCellParameter == "temperature") {
                  currentStorageCellReading = storageCell2Temp.toFloat();
                  if (updatedCellInfo.limitType == "max") {
                  new_tea_maker.cell2TemperatureUpperLimit = updatedCellInfo.limitValue;
                  }
                  else {
                  new_tea_maker.cell2TemperatureLowerLimit = updatedCellInfo.limitValue;
                  }
                }
                else {
                  currentStorageCellReading = storageCell2Humidity.toFloat();
                  if (updatedCellInfo.limitType == "max") {
                  new_tea_maker.cell2HumidityUpperLimit = updatedCellInfo.limitValue;
                  }
                  else {
                  new_tea_maker.cell2HumidityLowerLimit = updatedCellInfo.limitValue;
                  }
                }
              }
              else if (updatedCellInfo.storageCellNumber == 3){
                if (updatedCellInfo.storageCellParameter == "temperature") {
                  currentStorageCellReading = storageCell3Temp.toFloat();
                  if (updatedCellInfo.limitType == "max") {
                  new_tea_maker.cell3TemperatureUpperLimit = updatedCellInfo.limitValue;
                  }
                  else {
                  new_tea_maker.cell3TemperatureLowerLimit = updatedCellInfo.limitValue;
                  }
                }
                else {
                  currentStorageCellReading = storageCell3Humidity.toFloat();
                  if (updatedCellInfo.limitType == "max") {
                  new_tea_maker.cell3HumidityUpperLimit = updatedCellInfo.limitValue;
                  }
                  else {
                  new_tea_maker.cell3HumidityLowerLimit = updatedCellInfo.limitValue;
                  }
                }
              }
              else {
                Serial.println("Invalid storage cell number!");
              }
              new_tea_maker.checkTemperatureHumidityRange(updatedCellInfo.storageCellNumber, updatedCellInfo.storageCellParameter, updatedCellInfo.limitType, currentStorageCellReading);
            }

            /* Get current scale readings (temporary) */
            else if (header.indexOf("GET /getWeightReading") >= 0){
              currentLoadSensorReading = new_tea_maker.getCurrentWeight();
            }

            /* Updated CSS Information For HTML Page */
            client.println("<!DOCTYPE html>");
            client.println("<html>");
            client.println("<head>");
            client.println("<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">");
            client.println("<link rel=\"stylesheet\" href=\"https://cdnjs.cloudflare.com/ajax/libs/font-awesome/6.5.1/css/all.min.css\">");
            client.println("<link rel=\"icon\" href=\"data:,\">");
            client.println("<style>");
            client.println("html { font-family: Helvetica; margin: 0 auto; text-align: center; }");
            client.println(".container { display: flex; justify-content: space-around; gap: 20px; }");
            client.println(".column { flex: 1; padding: 10px; background-color: #f0f0ff; border-radius: 8px; box-shadow: 0 4px 6px rgba(0, 0, 0, 0.1); }");
            client.println(".header { text-align: center; font-size: 24px; font-weight: bold; margin-bottom: 20px; }");
            updateStartButtonCSS(client);
            updateStopButtonCSS(client);
            updatedDropdownButtonCSS(client);
            client.println("form { margin: 15px 0; }");
            client.println("</style>");
            client.println("</head>");
            client.println("<body>");
            client.println("<h1 class=\"header\">Automated Tea Dispenser</h1>");
            client.println("<div class=\"container\">");

            /* Column 1A: Temperature/Humidity/Level Readings */
            client.println("<div class=\"column\">");
            client.println("<h3>Storage Cell Readings</h3>");

            // Storage Cell 1 Readings
            client.println("<p><strong>Storage Cell 1:</strong></p>");
            // Storage Cell 1 Temperature
            client.println("<p>Temperature: " + storageCell1Temp + " F");
            new_tea_maker.displayStorageLimitLevels(1, "temperature", storageCell1Temp.toFloat(), client);
            new_tea_maker.displayHelpInfo("<p>Temp Upper Limit: " + String(new_tea_maker.cell1TemperatureUpperLimit) + " F<br>Temp Lower Limit: " + String(new_tea_maker.cell1TemperatureLowerLimit) + " F</p>", client);
            client.println("</p>");
            // Storage Cell 1 Humidity
            client.println("<p>Humidity: " + storageCell1Humidity + " %");
            new_tea_maker.displayStorageLimitLevels(1, "humidity", storageCell1Humidity.toFloat(), client);
            new_tea_maker.displayHelpInfo("<p>Humidity Upper Limit: " + String(new_tea_maker.cell1HumidityUpperLimit) + " %<br>Humidity Lower Limit: " + String(new_tea_maker.cell1HumidityLowerLimit) + " %</p>", client);
            client.println("</p>");
            // Storage Cell 1 Level
            if (!storageCell1LevelsLow){client.println("<p>Level: Good!</p>");}
            else {client.println("<p>Level: Low!</p>");}

            // Storage Cell 2 Readings
            client.println("<p><strong>Storage Cell 2:</strong></p>");
            // Storage Cell 2 Temperature
            client.println("<p>Temperature: " + storageCell2Temp + " F");
            new_tea_maker.displayStorageLimitLevels(2, "temperature", storageCell2Temp.toFloat(), client);
            new_tea_maker.displayHelpInfo("<p>Temp Upper Limit: " + String(new_tea_maker.cell2TemperatureUpperLimit) + " F<br>Temp Lower Limit: " + String(new_tea_maker.cell2TemperatureLowerLimit) + " F</p>", client);
            client.println("</p>");
            // Storage Cell 2 Humidity
            client.println("<p>Humidity: " + storageCell2Humidity + " %");
            new_tea_maker.displayStorageLimitLevels(2, "humidity", storageCell2Humidity.toFloat(), client);
            new_tea_maker.displayHelpInfo("<p>Humidity Upper Limit: " + String(new_tea_maker.cell2HumidityUpperLimit) + " %<br>Humidity Lower Limit: " + String(new_tea_maker.cell2HumidityLowerLimit) + " %</p>", client);
            client.println("</p>");
            // Storage Cell 2 Level
            if (!storageCell2LevelsLow){client.println("<p>Level: Good!</p>");}
            else {client.println("<p>Level: Low!</p>");}

            // Storage Cell 3 Readings
            client.println("<p><strong>Storage Cell 3:</strong></p>");
            // Storage Cell 3 Temperature
            client.println("<p>Temperature: " + storageCell3Temp + " F");
            new_tea_maker.displayStorageLimitLevels(3, "temperature", storageCell3Temp.toFloat(), client);
            new_tea_maker.displayHelpInfo("<p>Temp Upper Limit: " + String(new_tea_maker.cell3TemperatureUpperLimit) + " %<br>Temp Lower Limit: " + String(new_tea_maker.cell3TemperatureLowerLimit) + " %</p>", client);
            client.println("</p>");
            // Storage Cell 3 Humidity
            client.println("<p>Humidity: " + storageCell3Humidity + " %");
            new_tea_maker.displayStorageLimitLevels(3, "humidity", storageCell3Humidity.toFloat(), client);
            new_tea_maker.displayHelpInfo("<p>Humidity Upper Limit: " + String(new_tea_maker.cell3HumidityUpperLimit) + " %<br>Humidity Lower Limit: " + String(new_tea_maker.cell3HumidityLowerLimit) + " %</p>", client);
            client.println("</p>");
            // Storage Cell 3 Level
            if (!storageCell3LevelsLow){client.println("<p>Level: Good!</p>");}
            else {client.println("<p>Level: Low!</p>");}

            client.println("<form action=\"/updateStorageReadings\" method=\"GET\">");
            client.println("<input type=\"submit\" class=\"button\" value=\"Update Readings\">");
            client.println("</form>");

            /* Column 1B: Temperature/Humidity Range Settings */
            client.println("<p><strong>Set Temperature/Humidity Ranges:</strong></p>");
            client.println("<form action=\"/setCellRange\" method=\"GET\" style=\"display: flex; flex-direction: column;\">");
            // Buttons for selecting storage cell
            client.println("<fieldset style=\"margin-bottom: 15px;\">");
            client.println("<legend>Select Storage Cell:</legend>");
            client.println("<label><input type=\"radio\" name=\"storageCell\" value=\"1\" required> Storage Cell 1</label><br>");
            client.println("<label><input type=\"radio\" name=\"storageCell\" value=\"2\"> Storage Cell 2</label><br>");
            client.println("<label><input type=\"radio\" name=\"storageCell\" value=\"3\"> Storage Cell 3</label>");
            client.println("</fieldset>");
            // Buttons for selecting temperature or humidity
            client.println("<fieldset style=\"margin-bottom: 15px;\">");
            client.println("<legend>Select Condition:</legend>");
            client.println("<label><input type=\"radio\" name=\"storageCellParameter\" value=\"temperature\" required> Temperature</label><br>");
            client.println("<label><input type=\"radio\" name=\"storageCellParameter\" value=\"humidity\"> Humidity</label>");
            client.println("</fieldset>");
            // Buttons for selecting max or min
            client.println("<fieldset style=\"margin-bottom: 15px;\">");
            client.println("<legend>Select Limit:</legend>");
            client.println("<label><input type=\"radio\" name=\"limitType\" value=\"max\" required> Max</label><br>");
            client.println("<label><input type=\"radio\" name=\"limitType\" value=\"min\"> Min</label>");
            client.println("</fieldset>");
            // Input field for temperature or humidity value
            client.println("<label for=\"limitValue\" style=\"margin-right: 10px;\">Set Value:</label>");
            client.println("<input type=\"number\" id=\"limitValue\" name=\"limitValue\" step=\"0.01\" style=\"margin-right: 10px;\">");
            client.println("<input type=\"submit\" class=\"button\" value=\"Update Value\">");
            client.println("</form>");
            client.println("</div>");

            /* Column 2A: Dispensing Tea Amounts */
            client.println("<div class=\"column\">");
            client.println("<h3>Dispense Tea</h3>");
            client.println("<form action=\"/setBlendValues\" method=\"GET\">");
            client.println("<label for=\"blendAmount1\">Blend 1 Amount (grams):</label>");
            client.println("<input type=\"number\" id=\"blendAmount1\" name=\"blendAmount1\" step=\"0.01\" required><br><br>");
            client.println("<label for=\"blendAmount2\">Blend 2 Amount (grams):</label>");
            client.println("<input type=\"number\" id=\"blendAmount2\" name=\"blendAmount2\" step=\"0.01\" required><br><br>");
            client.println("<label for=\"blendAmount3\">Blend 3 Amount (grams):</label>");
            client.println("<input type=\"number\" id=\"blendAmount3\" name=\"blendAmount3\" step=\"0.01\" required><br><br>");
            client.println("<input type=\"submit\" class=\"button\" value=\"Start Tea Dispensing\">");
            client.println("</form>");

            /* Column 2A: Dispensing Tea Amounts (Dropdown) */
            client.println("<div class=\"dropdown-container\">");
            client.println("<form action='/setBlendValuesDropdown' method='get'>");
            // Blend 1 Amount
            client.println("<label for=\"blendAmount1\">Blend 1 Amount (grams):</label>");
            client.println("<select name=\"blendAmount1\" id=\"blendAmount1\">");
            client.println("<option value=\"0\">None</option>");
            client.println("<option value=\"0.2\">Light steep</option>");
            client.println("<option value=\"0.4\">Medium steep</option>");
            client.println("<option value=\"0.6\">Dark steep</option>");
            client.println("</select><br><br>");
            // Blend 2 Amount
            client.println("<label for=\"blendAmount2\">Blend 2 Amount (grams):</label>");
            client.println("<select name=\"blendAmount2\" id=\"blendAmount2\">");
            client.println("<option value=\"0\">None</option>");
            client.println("<option value=\"0.2\">Light steep</option>");
            client.println("<option value=\"0.4\">Medium steep</option>");
            client.println("<option value=\"0.6\">Dark steep</option>");
            client.println("</select><br><br>");
            // Blend 3 Amount
            client.println("<label for=\"blendAmount3\">Blend 3 Amount (grams):</label>");
            client.println("<select name=\"blendAmount3\" id=\"blendAmount3\">");
            client.println("<option value=\"0\">None</option>");
            client.println("<option value=\"0.2\">Light steep</option>");
            client.println("<option value=\"0.4\">Medium steep</option>");
            client.println("<option value=\"0.6\">Dark steep</option>");
            client.println("</select><br><br>");

            // Submit button
            client.println("<input type=\"submit\" value=\"Confirm Selection\" class=\"button\">");
            client.println("</form>");
            client.println("</div>");

            /* Column 2B: Get Previous Dispensing Cycle Results */
            client.println("<h3>Previous Dispensing Cycle Results</h3>");
            client.println("<p><strong>Blend 1:</strong></p>");
            client.println("<p>Amount Requested: " + String(new_tea_maker.storageCell1LastAmountRequested, 3) + "</p>");
            client.println("<p>Amount Dispensed: " + String(new_tea_maker.storageCell1LastAmountDispensed, 3) + "</p>");
            client.println("<p><strong>Blend 2:</strong></p>");
            client.println("<p>Amount Requested: " + String(new_tea_maker.storageCell2LastAmountRequested, 3) + "</p>");
            client.println("<p>Amount Dispensed: " + String(new_tea_maker.storageCell2LastAmountDispensed, 3) + "</p>");
            client.println("<p><strong>Blend 3:</strong></p>");
            client.println("<p>Amount Requested: " + String(new_tea_maker.storageCell3LastAmountRequested, 3) + "</p>");
            client.println("<p>Amount Dispensed: " + String(new_tea_maker.storageCell3LastAmountDispensed, 3) + "</p>");

            /* Column 2C: Get Weight Reading */
            client.println("<h3>Load Sensor Reading</h3>");
            client.println("<form action=\"/getWeightReading\" method=\"GET\">");
            client.println("<p>Current Weight: " + String(currentLoadSensorReading) + " g</p>");
            client.println("<input type=\"submit\" class=\"button\" value=\"Get Current Weight\">");
            client.println("</form><br>");
            client.println("</div>");
            
            /* Column 3: Motor Debugging */
            client.println("<div class=\"column\">");
            client.println("<h3>Control Motors</h3>");
            // Motor 1 Start and Stop
            client.println("<form action=\"/setStepsMotor1\" method=\"GET\">");
            client.println("<label for=\"motor1Steps\">Motor 1 Steps:</label>");
            client.println("<input type=\"number\" id=\"motor1Steps\" name=\"motor1Steps\"><br><br>");
            client.println("<input type=\"submit\" class=\"button\" value=\"Rotate Motor 1\">");
            client.println("</form>");
            client.println("<form action=\"/stopMotor1\" method=\"GET\">");
            client.println("<input type=\"submit\" class=\"button stop\" value=\"Stop Motor 1\">");
            client.println("</form><br>");
            // Motor 2 Start and Stop
            client.println("<form action=\"/setStepsMotor2\" method=\"GET\">");
            client.println("<label for=\"motor2Steps\">Motor 2 Steps:</label>");
            client.println("<input type=\"number\" id=\"motor2Steps\" name=\"motor2Steps\"><br><br>");
            client.println("<input type=\"submit\" class=\"button\" value=\"Rotate Motor 2\">");
            client.println("</form>");
            client.println("<form action=\"/stopMotor2\" method=\"GET\">");
            client.println("<input type=\"submit\" class=\"button stop\" value=\"Stop Motor 2\">");
            client.println("</form><br>");
            // Motor 3 Start and Stop
            client.println("<form action=\"/setStepsMotor3\" method=\"GET\">");
            client.println("<label for=\"motor3Steps\">Motor 3 Steps:</label>");
            client.println("<input type=\"number\" id=\"motor3Steps\" name=\"motor3Steps\"><br><br>");
            client.println("<input type=\"submit\" class=\"button\" value=\"Rotate Motor 3\">");
            client.println("</form>");
            client.println("<form action=\"/stopMotor3\" method=\"GET\">");
            client.println("<input type=\"submit\" class=\"button stop\" value=\"Stop Motor 3\">");
            client.println("</form>");
            client.println("</div>");

            client.println("</div>");
            client.println("</body>");
            client.println("</html>");

            // The HTTP response ends with another blank line
            client.println();

            // Break out of the while loop
            break;
          } else {
            currentLine = "";
          }
        } else if (c != '\r') {
          currentLine += c;
        }
      }
    }
    // Clear the header variable
    header = "";
    // Close the connection
    client.stop();
    Serial.println("Client disconnected.");
    Serial.println("");
  }

  /* Logic to execute specific commands depending on what flags were read after the HTML request was received */
  // Start and stop motors
  if (new_tea_maker.checkMotorRotationRequest(1) == true) {
    new_tea_maker.rotate_storage_motor(1, motor1Spins);
  }
  else if (new_tea_maker.checkMotorRotationRequest(2) == true) {
    new_tea_maker.rotate_storage_motor(2, motor2Spins);
  }
  else if (new_tea_maker.checkMotorRotationRequest(3) == true) {
    new_tea_maker.rotate_storage_motor(3, motor3Spins);
  }

  // Dispense from storage cells
  else if (new_tea_maker.dispenseRequested == true){
    // Dispense from motor 1 first
    if (!new_tea_maker.storageCell1DispenseComplete && new_tea_maker.dispensingAmountValues[0] != 0){
      new_tea_maker.setMotorRotationRequest(true, 1);
      new_tea_maker.dispenseFromStorageCell(1);
      new_tea_maker.setMotorRotationRequest(false, 1);
    }

    // If motor 1 dispensing is complete, dispense from motor 2 next
    else if (!new_tea_maker.storageCell2DispenseComplete && new_tea_maker.dispensingAmountValues[1] != 0){
      new_tea_maker.setMotorRotationRequest(true, 2);
      new_tea_maker.dispenseFromStorageCell(2);
      new_tea_maker.setMotorRotationRequest(false, 2);
    }

    // If motor 1 and 2 dispensing is complete, dispense from motor 3 last
    else if (!new_tea_maker.storageCell3DispenseComplete && new_tea_maker.dispensingAmountValues[2] != 0){
      new_tea_maker.setMotorRotationRequest(true, 3);
      new_tea_maker.dispenseFromStorageCell(3);
      new_tea_maker.setMotorRotationRequest(false, 3);
    }

    // If all motors have dispensed, reset the dispensing flags
    else {
      Serial.println("All motors have dispensed tea leaves!");
      Serial.println("Requested Blend Dispensed!");
      new_tea_maker.dispenseRequested = false;
      new_tea_maker.dispensingAmountValues.assign(new_tea_maker.dispensingAmountValues.size(), 0);
      new_tea_maker.totalAmountDispensed = 0;
      new_tea_maker.tareWeight = 0;
      new_tea_maker.storageCell1DispenseComplete = false;
      new_tea_maker.storageCell2DispenseComplete = false;
      new_tea_maker.storageCell3DispenseComplete = false;
    }
  }
  
  /* Requirements and Verifications */
  // Control subsytem test #1
  //new_tea_maker.control_subsystem_test_1();
}
