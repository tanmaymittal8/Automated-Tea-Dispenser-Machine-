#include "WiFiClient.h"
#include <vector>
#ifndef HTMLHELPERS_H
#define HTMLHELPERS_H

#include <Arduino.h>

struct storageCellLimit{
  int storageCellNumber;
  String storageCellParameter;
  String limitType;
  float limitValue;
};

void updateStartButtonCSS(WiFiClient client);

void updateStopButtonCSS(WiFiClient client);

void updatedDropdownButtonCSS(WiFiClient client);

int motorStepsRequestHandler(String header, int motorNumber);

std::vector<float> setBlendValuesHandler(String header);

void setStorageCellRangeHandler(String header, storageCellLimit* buffer);

#endif