#pragma once

// BLE server for the rack node (and a phone)
// commands: OPEN CLOSE STOP POS:n LEFT RIGHT SETCLOSED SETOPEN HOME CAL STALL:x OTA:url
void bleInit();
void notifyStatus();
