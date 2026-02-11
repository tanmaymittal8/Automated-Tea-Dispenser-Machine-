#include "esp32-hal-gpio.h"
#include "HardwareSerial.h"
#include "motor.h"

#define MOTORSPEED 5
#define INCREMENTSIZE 5

stepperMotor::stepperMotor(int _enable1, int _enable2, int _enable3, int _enable4, int _stepsPerRevolution)
                              : stepsPerRevolution(_stepsPerRevolution), 
                              dispensingStepper(_stepsPerRevolution, _enable1, _enable3, _enable2, _enable4){
  dispensingStepper.setSpeed(MOTORSPEED);
  enablePins.push_back(_enable1);
  enablePins.push_back(_enable2);
  enablePins.push_back(_enable3);
  enablePins.push_back(_enable4);
  stepsRequested = -1;
  stepsRemaining = -1;
  stepIncrementSize = INCREMENTSIZE;
  motorRotationRequested = false;
  Serial.println("New stepper motor initialized!");
}

void stepperMotor::stepClockwise(int steps){
  Serial.print("Spinning motor clockwise! ");
  if(steps == 0){
    dispensingStepper.step(stepsPerRevolution);
    Serial.printf("(%d times)\n", stepsPerRevolution);
  }
  // This is a new rotation request, so set the corresponding variables accordingly
  else if (stepsRemaining == -1){
    stepsRequested = steps;
    stepsRemaining = steps;
    if (stepsRemaining > stepIncrementSize) {
      //Serial.printf("Stepping %d steps (%d/%d)\n", stepIncrementSize, stepsRequested - stepsRemaining, stepsRequested);
      dispensingStepper.step(stepIncrementSize);
      stepsRemaining -= stepIncrementSize;
    }
    else {
      //Serial.printf("Stepping %d steps (%d/%d)\n", stepsRemaining, stepsRequested - stepsRemaining, stepsRequested);
      dispensingStepper.step(stepsRemaining);
      stepsRequested = -1;
      stepsRemaining = -1;
      Serial.println("Motor stepping complete!");
      motorRotationRequested = false;
      disableMotor();//testing
    }
  }
  // A previous rotation was requested, so make the necessary number of steps 
  else{
    if (stepsRemaining > stepIncrementSize) {
      //Serial.printf("Stepping %d steps (%d/%d)\n", stepIncrementSize, stepsRequested - stepsRemaining, stepsRequested);
      dispensingStepper.step(stepIncrementSize);
      stepsRemaining -= stepIncrementSize;
    }
    else {
      //Serial.printf("Stepping %d steps (%d/%d)\n", stepsRemaining, stepsRequested - stepsRemaining, stepsRequested);
      dispensingStepper.step(stepsRemaining);
      stepsRequested = -1;
      stepsRemaining = -1;
      Serial.println("Motor stepping complete!");
      motorRotationRequested = false;
      disableMotor();//testing
    }
    // dispensingStepper.step(steps);
    // Serial.printf("(%d times)\n", steps);
  }
}

void stepperMotor::stepCounterclockwise(int steps){
  Serial.println("Spinning motor counter-clockwise!");
  if(steps == 0){
    dispensingStepper.step(-stepsPerRevolution);
    Serial.printf("(%d times)\n", stepsPerRevolution);
  }
  else{
    dispensingStepper.step(-steps);
    Serial.printf("(%d times)\n", steps);
  }
}

void stepperMotor::disableMotor(){
  for (int pin : enablePins) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW); // Disable motor when not in use
  }
  Serial.println("Motor disabled!");
}