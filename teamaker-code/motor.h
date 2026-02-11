#ifndef MOTOR_H
#define MOTOR_H

#include <Arduino.h>
#include <Stepper.h>
#include <vector>

class stepperMotor{
public:
  int stepsPerRevolution;
  std::vector<int> enablePins;
  Stepper dispensingStepper;
  bool motorRotationRequested;
  int stepsRequested;
  int stepsRemaining;
  int stepIncrementSize;

  stepperMotor(int _enable1, int _enable2, int _enable3, int _enable4, int _stepsPerRevolution);
  
  void stepClockwise(int steps = 0);
  
  void stepCounterclockwise(int steps = 0);

  void disableMotor();

};

#endif