#include "window_link.h"
#include <NimBLEDevice.h>
#include "state.h"

#define SVC_UUID "7d1a0001-5c2f-4c8e-9b1a-3f0e6a1c2b01"
#define CMD_UUID "7d1a0002-5c2f-4c8e-9b1a-3f0e6a1c2b01"
#define STATUS_UUID "7d1a0003-5c2f-4c8e-9b1a-3f0e6a1c2b01"

static NimBLEAddress windowAddr;
static volatile bool windowFound = false;

struct ScanCallbacks : NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *dev) override {
    if (!dev->isAdvertisingService(NimBLEUUID(SVC_UUID))) return;
    windowAddr = dev->getAddress();
    windowFound = true;
    NimBLEDevice::getScan()->stop();
  }
} static scanCallbacks;

static void onWindowStatus(NimBLERemoteCharacteristic *, uint8_t *data, size_t len, bool) {
  LOCK();
  len = min(len, sizeof(st.windowJson) - 1);
  memcpy(st.windowJson, data, len);
  st.windowJson[len] = 0;
  st.windowDirty = true;
  UNLOCK();
}

static NimBLERemoteCharacteristic *connectWindow(NimBLEClient *client) {
  if (!client->connect(windowAddr)) return nullptr;
  NimBLERemoteService *svc = client->getService(SVC_UUID);
  NimBLERemoteCharacteristic *cmd = svc ? svc->getCharacteristic(CMD_UUID) : nullptr;
  NimBLERemoteCharacteristic *status = svc ? svc->getCharacteristic(STATUS_UUID) : nullptr;
  if (!cmd || !status) {
    client->disconnect();
    return nullptr;
  }
  status->subscribe(true, onWindowStatus);
  return cmd;
}

void bleTask(void *) {
  NimBLEDevice::init("SleepRackNode");
  NimBLEDevice::setMTU(185);
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanCallbacks);
  scan->setActiveScan(true);
  NimBLEClient *client = NimBLEDevice::createClient();
  NimBLERemoteCharacteristic *cmdChr = nullptr;
  BleMsg msg;
  while (true) {
    bool linked = client->isConnected() && cmdChr;
    LOCK();
    st.windowLinked = linked;
    UNLOCK();
    if (linked) {
      if (xQueueReceive(bleQueue, &msg, pdMS_TO_TICKS(200)))
        cmdChr->writeValue((uint8_t *)msg.text, strlen(msg.text), true);
      continue;
    }
    if (windowFound) {
      windowFound = false;
      cmdChr = connectWindow(client);
    } else if (!scan->isScanning()) {
      cmdChr = nullptr;
      scan->start(5000);
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}
