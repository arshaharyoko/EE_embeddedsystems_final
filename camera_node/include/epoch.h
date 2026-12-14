#pragma once

// 30 s restlessness epochs built from pose motion, published over MQTT (numbers only, never images)
void epochStart();
void processFrame();
bool epochDue();
void publishEpoch();
