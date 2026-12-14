#include "ble_link.h"
#include <NimBLEDevice.h>
#include "state.h"

#define SVC_UUID "7d1a0001-5c2f-4c8e-9b1a-3f0e6a1c2b01"
#define CMD_UUID "7d1a0002-5c2f-4c8e-9b1a-3f0e6a1c2b01"
#define STATUS_UUID "7d1a0003-5c2f-4c8e-9b1a-3f0e6a1c2b01"

static NimBLEServer *server;
static NimBLECharacteristic *statusChr;

void notifyStatus() {
  char buf[180];
  int n = snprintf(buf, sizeof(buf), "{\"pos\":%.0f,\"state\":\"%s\",\"fault\":\"%s\",\"v\":%.2f,\"i\":%.2f,\"close_r\":%.2f,\"travel\":%lu,\"wound\":%.0f}",
                   pos, motorState, fault, volts, amps, closeRatio, (unsigned long)travelMs, woundMs);
  statusChr->setValue((uint8_t *)buf, n);
  if (server->getConnectedCount()) statusChr->notify();
}

static void handleCommand(String raw) {
  raw.trim();
  String s = raw;
  s.toUpperCase();

  if (s == "STOP") {
    xQueueReset(cmdQueue); // a move still waiting in the queue must not start after STOP
    stopFlag = true;
    return;
  }
  if (s.startsWith("OTA:")) {
    otaUrl = raw.substring(4);
    otaPending = true;
    return;
  }
  if (s.startsWith("STALL:")) {
    float a = s.substring(6).toFloat();
    if (a > 0.1 && a < 5) {
      stallAmps = a;
      prefs.putFloat("stallA", a);
    }
    notifyStatus();
    return;
  }

  Cmd c;
  if (s == "LEFT") {
    c = {CMD_JOG, -1};
  } else if (s == "RIGHT") {
    c = {CMD_JOG, 1};
  } else if (s == "SETCLOSED") {
    c = {CMD_SET_CLOSED, 0};
  } else if (s == "SETOPEN") {
    c = {CMD_SET_OPEN, 0};
  } else if (s == "OPEN") {
    c = {CMD_POS, 100};
  } else if (s == "CLOSE") {
    c = {CMD_POS, 0};
  } else if (s == "HOME") {
    c = {CMD_HOME, 0};
  } else if (s == "CAL") {
    c = {CMD_CAL, 0};
  } else if (s.startsWith("POS:")) {
    c = {CMD_POS, (int)s.substring(4).toInt()};
  } else {
    return;
  }
  xQueueSend(cmdQueue, &c, 0);
}

struct CmdCallbacks : NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *chr, NimBLEConnInfo &) override {
    handleCommand(chr->getValue().c_str());
  }
};

struct ServerCallbacks : NimBLEServerCallbacks {
  void onConnect(NimBLEServer *, NimBLEConnInfo &) override {
    notifyStatus();
    NimBLEDevice::startAdvertising(); // a phone can connect beside the rack node
  }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override {
    NimBLEDevice::startAdvertising();
  }
};

void bleInit() {
  NimBLEDevice::init("SleepWindowNode");
  NimBLEDevice::setMTU(185);
  server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());
  NimBLEService *svc = server->createService(SVC_UUID);
  svc->createCharacteristic(CMD_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR)->setCallbacks(new CmdCallbacks());
  statusChr = svc->createCharacteristic(STATUS_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->setName("SleepWindowNode");
  adv->addServiceUUID(SVC_UUID);
  adv->enableScanResponse(true);
  adv->start();
}
