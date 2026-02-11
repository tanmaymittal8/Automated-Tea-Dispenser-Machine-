#include <vector>
#include "htmlHelpers.h"

void updateStartButtonCSS(WiFiClient client) {
  client.println(".button {");
  client.println("box-shadow: 3px 4px 0px 0px #3dc21b;");
  client.println("background: linear-gradient(to bottom, #44c767, #5cbf2a);");
  client.println("background-color: #44c767;");
  client.println("border-radius: 18px;");
  client.println("border: 1px solid #18ab29;");
  client.println("display: inline-block;");
  client.println("cursor: pointer;");
  client.println("color: #ffffff;");
  client.println("font-family: Arial;");
  client.println("font-size: 17px;");
  client.println("padding: 7px 25px;");
  client.println("text-decoration: none;");
  client.println("text-shadow: 0px 1px 0px #2f6627;");
  client.println("}");

}

void updateStopButtonCSS(WiFiClient client) { 
  client.println(".button.stop {");
  client.println("box-shadow: 3px 4px 0px 0px #8a2a21;");
  client.println("background: linear-gradient(to bottom, #c62d1f, #f24437);");
  client.println("background-color: #c62d1f;");
  client.println("border-radius: 18px;");
  client.println("border: 1px solid #d02718;");
  client.println("display: inline-block;");
  client.println("cursor: pointer;");
  client.println("color: #ffffff;");
  client.println("font-family: Arial;");
  client.println("font-size: 17px;");
  client.println("padding: 7px 25px;");
  client.println("text-decoration: none;");
  client.println("text-shadow: 0px 1px 0px #810e05;");
  client.println("}");
}

void updatedDropdownButtonCSS(WiFiClient client) {
  client.println(".dropdown-container {margin: 20px auto; width: 300px;}");
  client.println("select {width: 50%; padding: 12px; font-size: 18px; border: 2px solid #4CAF50; border-radius: 5px; background-color: white; cursor: pointer;}");
  client.println( "select:hover { border-color: #45a049;}");
  client.println( "select:focus { outline: none; box-shadow: 0 0 5px rgba(76, 175, 80, 0.5);}");
  client.println("option { padding: 12px; font-size: 16px;}");
}

int motorStepsRequestHandler(String header, int motorNumber) {
  int steps = 0;

  switch (motorNumber) {
    case 1: 
    {
      Serial.println("Motor 1 Spin Requested!");
      int stepsHeaderIndex = header.indexOf("motor1Steps=");
      int stepsHeaderIndexEnd = header.indexOf(" ", stepsHeaderIndex);
      // Serial.println(stepsHeaderIndex);
      // Serial.println(stepsHeaderIndexEnd);
      String stepsValue = header.substring(stepsHeaderIndex + strlen("motor1Steps="), stepsHeaderIndexEnd);
      steps = stepsValue.toInt();
      break;
    }
    case 2: 
    {
      Serial.println("Motor 2 Spin Requested!");
      int stepsHeaderIndex = header.indexOf("motor2Steps=");
      int stepsHeaderIndexEnd = header.indexOf(" ", stepsHeaderIndex);
      // Serial.println(stepsHeaderIndex);
      // Serial.println(stepsHeaderIndexEnd);
      String stepsValue = header.substring(stepsHeaderIndex + strlen("motor2Steps="), stepsHeaderIndexEnd);
      steps = stepsValue.toInt();
      break;
    }
    case 3: 
    {
      Serial.println("Motor 3 Spin Requested!");
      int stepsHeaderIndex = header.indexOf("motor3Steps=");
      int stepsHeaderIndexEnd = header.indexOf(" ", stepsHeaderIndex);
      // Serial.println(stepsHeaderIndex);
      // Serial.println(stepsHeaderIndexEnd);
      String stepsValue = header.substring(stepsHeaderIndex + strlen("motor3Steps="), stepsHeaderIndexEnd);
      steps = stepsValue.toInt();
      break;
    }
    default:
      Serial.println("Invalid Motor Spin Requested!");
      break;
  }
  return steps;
}

std::vector<float> setBlendValuesHandler(String header) {
  std::vector<float> blendValues(3);

  int amountIndex = header.indexOf("blendAmount1=");
  int amountIndexEnd = header.indexOf("&", amountIndex);
  float blend1Amount = 0;
  // Serial.println(amountIndex);
  // Serial.println(amountIndexEnd);
  String amountValue = header.substring(amountIndex + strlen("blendAmount1="), amountIndexEnd);
  blend1Amount = amountValue.toFloat();
  Serial.print("Storage Cell 1 Dispensing Amount: ");
  Serial.println(blend1Amount);

  amountIndex = header.indexOf("blendAmount2=");
  amountIndexEnd = header.indexOf("&", amountIndex);
  float blend2Amount = 0;
  // Serial.println(amountIndex);
  // Serial.println(amountIndexEnd);
  amountValue = header.substring(amountIndex + strlen("blendAmount2="), amountIndexEnd);
  blend2Amount = amountValue.toFloat();
  Serial.print("Storage Cell 2 Dispensing Amount: ");
  Serial.println(blend2Amount);

  amountIndex = header.indexOf("blendAmount3=");
  amountIndexEnd = header.indexOf("&", amountIndex);
  float blend3Amount = 0;
  // Serial.println(amountIndex);
  // Serial.println(amountIndexEnd);
  amountValue = header.substring(amountIndex + strlen("blendAmount3="), amountIndexEnd);
  blend3Amount = amountValue.toFloat();
  Serial.print("Storage Cell 3 Dispensing Amount: ");
  Serial.println(blend3Amount);

  blendValues[0] = blend1Amount;
  blendValues[1] = blend2Amount;
  blendValues[2] = blend3Amount;
  return blendValues;
}

// Helps extract the storage cell number, limit type, and limit value when updating a max/min temperature/humidity
void setStorageCellRangeHandler(String header, storageCellLimit *buffer) {
  int parameterIndex = header.indexOf("storageCell=");
  int parameterIndexEnd = header.indexOf("&", parameterIndex);
  int storageCellNumber = 0;
  String storageCellNumberValue = header.substring(parameterIndex + strlen("storageCell="), parameterIndexEnd);
  storageCellNumber = storageCellNumberValue.toInt();
  Serial.printf("Updating Storage Cell #%d\n", storageCellNumber);

  parameterIndex = header.indexOf("storageCellParameter=");
  parameterIndexEnd = header.indexOf("&", parameterIndex);
  String storageCellParameter = "";
  String storageCellParameterValue = header.substring(parameterIndex + strlen("storageCellParameter="), parameterIndexEnd);
  storageCellParameter = storageCellParameterValue;
  Serial.print("Setting new " + storageCellParameter + "\n");

  parameterIndex = header.indexOf("limitType=");
  parameterIndexEnd = header.indexOf("&", parameterIndex);
  String limitType = "";
  String limitTypeValue = header.substring(parameterIndex + strlen("limitType="), parameterIndexEnd);
  limitType = limitTypeValue;
  Serial.print("Setting new " + limitType + "\n");

  parameterIndex = header.indexOf("limitValue=");
  parameterIndexEnd = header.indexOf("&", parameterIndex);
  float limitValue = 0;
  String limitValueValue = header.substring(parameterIndex + strlen("limitValue="), parameterIndexEnd);
  limitValue = limitValueValue.toFloat();
  Serial.printf("New value is %f\n", limitValue);
  Serial.println(limitValue);

  buffer->storageCellNumber = storageCellNumber;
  buffer->storageCellParameter = storageCellParameter;
  buffer->limitType = limitType;
  buffer->limitValue = limitValue;
}