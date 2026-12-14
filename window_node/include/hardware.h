#pragma once

// relay H-bridge (K1 open, K2 close) with low-side PWM, shunt and divider sensing
void hardwareSetup();
void relaysOff();
void setDuty(float f);
float readVolts();
float readAmps();
bool limitHit(int pin); // false for a pin of -1
