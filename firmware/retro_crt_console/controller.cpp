#include <Arduino.h>
#include <Preferences.h>
#include "hw_config.h"
#include "controller.h"
#include <EspUsbHost.h>
#include <NimBLEDevice.h>

// ====================================================================
// CONTROLLER DRIVER: USB HOST & BLUETOOTH LE (BLE) GAMEPAD
// ====================================================================
// Dette modul samler knaptryk fra to kilder:
// 1. USB OTG-porten: Kablede controllers (fx SNES USB gamepad, VID:0810, PID:e501)
// 2. Bluetooth LE (NimBLE): Trådløse controllers (fx iPega PG-9083 i iOS/DirectPlay mode)
//
// Knaptrykkene slås sammen (OR-logik) til en 32-bit NES tilstands-variabel,
// hvor 0 = knap trykket ned (aktiv lav) og 1 = knap sluppet.
// ====================================================================

static EspUsbHost usbHost;

// Det samlede NES gamepad-register (bit 0..7 svarer til de originale NES taster)
// Bit 0: Op, Bit 1: Ned, Bit 2: Venstre, Bit 3: Højre
// Bit 4: Select, Bit 5: Start, Bit 6: A, Bit 7: B
static volatile uint32_t global_nes_pad = 0xFFFFFFFF;

// Knaptilstand for USB-controlleren (true = trykket)
static volatile bool u_btn_up = false, u_btn_down = false, u_btn_left = false, u_btn_right = false;
static volatile bool u_btn_select = false, u_btn_start = false, u_btn_a = false, u_btn_b = false;
static volatile bool u_btn_x = false, u_btn_y = false;

// Knaptilstand for Bluetooth (BLE) controlleren (true = trykket)
static volatile bool b_btn_up = false, b_btn_down = false, b_btn_left = false, b_btn_right = false;
static volatile bool b_btn_select = false, b_btn_start = false, b_btn_a = false, b_btn_b = false;
static volatile bool b_btn_x = false, b_btn_y = false;

/**
 * update_nes_state()
 * Slår knaptryk fra både kablet USB og trådløs Bluetooth sammen til ét NES-bitmønster.
 * Hvis en knap trykkes på enten USB ELLER Bluetooth, sættes den tilsvarende bit til 0 (aktiv lav).
 */
static void update_nes_state()
{
  uint32_t state = 0xFFFFFFFF;
  
  if (u_btn_up     || b_btn_up)     state &= ~(1 << 0);  // Bit 0: Op
  if (u_btn_down   || b_btn_down)   state &= ~(1 << 1);  // Bit 1: Ned
  if (u_btn_left   || b_btn_left)   state &= ~(1 << 2);  // Bit 2: Venstre
  if (u_btn_right  || b_btn_right)  state &= ~(1 << 3);  // Bit 3: Højre
  if (u_btn_select || b_btn_select) state &= ~(1 << 4);  // Bit 4: Select
  if (u_btn_start  || b_btn_start)  state &= ~(1 << 5);  // Bit 5: Start
  if (u_btn_a      || b_btn_a)      state &= ~(1 << 6);  // Bit 6: A
  if (u_btn_b      || b_btn_b)      state &= ~(1 << 7);  // Bit 7: B
  if (u_btn_x      || b_btn_x)      state &= ~(1 << 10); // Bit 10: X (bruges bl.a. til volumen op)
  if (u_btn_y      || b_btn_y)      state &= ~(1 << 11); // Bit 11: Y (bruges bl.a. til volumen ned)
  
  global_nes_pad = state;
}

// ====================================================================
// GEMT KNAPMAPPING & RAA DATA TIL OPSÆTNINGSMENU
// ====================================================================
static CustomGamepadMap s_custom_map;
static bool s_has_custom_map = false;
static uint8_t s_latest_raw[32] = {0};
static size_t s_latest_raw_len = 0;
static volatile uint32_t s_latest_raw_time = 0;
static String s_controller_name = "Ingen controller";
static bool s_usb_connected = false;

static bool check_binding(const ButtonBinding &bind, const uint8_t *pData, size_t length)
{
  if (bind.type == INPUT_NONE || bind.byte_idx >= length || pData == nullptr) return false;
  
  switch (bind.type) {
    case INPUT_BUTTON_BIT:
      return (pData[bind.byte_idx] & bind.bit_mask) != 0;
      
    case INPUT_HAT_SWITCH: {
      uint8_t h = pData[bind.byte_idx] & 0x0F;
      if (bind.val == 0) return (h == 0 || h == 1 || h == 7); // OP
      if (bind.val == 2) return (h == 1 || h == 2 || h == 3); // HØJRE
      if (bind.val == 4) return (h == 3 || h == 4 || h == 5); // NED
      if (bind.val == 6) return (h == 5 || h == 6 || h == 7); // VENSTRE
      return (h == bind.val);
    }
        
    case INPUT_AXIS_MIN:
      return (pData[bind.byte_idx] < 64);
      
    case INPUT_AXIS_MAX:
      return (pData[bind.byte_idx] > 192);
      
    default:
      return false;
  }
}

// ====================================================================
// 1. BLUETOOTH LE (BLE) HID MODTAGER & DEKODER
// ====================================================================
static NimBLEAdvertisedDevice* bleTargetDevice = nullptr;
static volatile bool bleDoConnect = false;
static NimBLEClient* pBleClient = nullptr;
static bool bleConnected = false;

/**
 * bleReportNotifyCallback()
 * Kaldes automatisk af NimBLE-biblioteket, hver gang den trådløse controller
 * sender en datapakke (HID input report) over luften.
 */
static void bleReportNotifyCallback(NimBLERemoteCharacteristic* pRemoteCharacteristic, uint8_t* pData, size_t length, bool isNotify)
{
  if (length < 2 || pData == nullptr) return;

  // Gem rå HID-rapport for kalibreringsguiden
  size_t copy_len = min(length, (size_t)32);
  memcpy(s_latest_raw, pData, copy_len);
  s_latest_raw_len = copy_len;
  s_latest_raw_time = millis();

  bool new_up = false, new_down = false, new_left = false, new_right = false;
  bool new_select = false, new_start = false, new_a = false, new_b = false;
  bool new_x = false, new_y = false;

  // 1. Dedikeret afkodning for iPega PG-9083S / standard 10-byte DirectPlay BLE
  uint8_t lx  = pData[0]; // Venstre stick X
  uint8_t ly  = pData[1]; // Venstre stick Y
  uint8_t hat = pData[4]; // D-pad Hat switch

  // D-pad (Byte 4)
  if (hat == 0 || hat == 1 || hat == 7) new_up = true;
  if (hat == 1 || hat == 2 || hat == 3) new_right = true;
  if (hat == 3 || hat == 4 || hat == 5) new_down = true;
  if (hat == 5 || hat == 6 || hat == 7) new_left = true;

  // Analog stick (Byte 0 og Byte 1)
  if (lx < 0x40) new_left = true;
  else if (lx > 0xC0) new_right = true;

  if (ly < 0x40) new_up = true;
  else if (ly > 0xC0) new_down = true;

  // Handlingsknapper (Byte 5): A, B, X, Y samt skulderknapper
  if (length > 5) {
    uint8_t b1 = pData[5];
    if (b1 & 0x01) new_a = true; // A-knap
    if (b1 & 0x02) new_b = true; // B-knap
    if (b1 & 0x04) { new_b = true; new_x = true; } // X-knap (NES B + X)
    if (b1 & 0x08) { new_a = true; new_y = true; } // Y-knap (NES A + Y)
    if (b1 & 0x10) new_b = true; // L1 (NES B)
    if (b1 & 0x20) new_a = true; // R1 (NES A)
  }

  // Start & Select knapper (Byte 6)
  if (length > 6) {
    uint8_t b2 = pData[6];
    if (b2 & 0x01) new_select = true; // Select
    if (b2 & 0x02) new_start = true;  // Start
    if (b2 & 0x04) new_select = true; // Ekstra Select / Back
    if (b2 & 0x08) new_start = true;  // Ekstra Start / Menu
  }

  // 2. Hvis brugeren har gemt en special-mapping og det IKKE er standardknapper, tilføj dem
  if (s_has_custom_map) {
    if (check_binding(s_custom_map.up, pData, length)) new_up = true;
    if (check_binding(s_custom_map.down, pData, length)) new_down = true;
    if (check_binding(s_custom_map.left, pData, length)) new_left = true;
    if (check_binding(s_custom_map.right, pData, length)) new_right = true;
    if (check_binding(s_custom_map.a, pData, length)) new_a = true;
    if (check_binding(s_custom_map.b, pData, length)) new_b = true;
    if (check_binding(s_custom_map.select, pData, length)) new_select = true;
    if (check_binding(s_custom_map.start, pData, length)) new_start = true;
  }

  // Gem tilstand og opdater samlet NES-status
  b_btn_up = new_up;
  b_btn_down = new_down;
  b_btn_left = new_left;
  b_btn_right = new_right;
  b_btn_select = new_select;
  b_btn_start = new_start;
  b_btn_a = new_a;
  b_btn_b = new_b;
  b_btn_x = new_x;
  b_btn_y = new_y;
  update_nes_state();
}

/**
 * MyClientCallbacks
 * Håndterer hændelser, når Bluetooth-klienten forbinder eller mister forbindelsen.
 */
class MyClientCallbacks : public NimBLEClientCallbacks {
  void onConnect(NimBLEClient* pClient) override {
    Serial.printf("\n[BLE] Forbundet til controller: %s\n", pClient->getPeerAddress().toString().c_str());
    bleConnected = true;
  }

  void onDisconnect(NimBLEClient* pClient, int reason) override {
    Serial.printf("\n[BLE] Controller afbrudt (aarsag %d). Starter scanning igen...\n", reason);
    bleConnected = false;
    b_btn_up = b_btn_down = b_btn_left = b_btn_right = false;
    b_btn_select = b_btn_start = b_btn_a = b_btn_b = false;
    b_btn_x = b_btn_y = false;
    update_nes_state();
    // Genoptag scanning automatisk efter afbrydelse
    NimBLEDevice::getScan()->start(0, false, true);
  }
};

static MyClientCallbacks bleClientCallbacks;

/**
 * MyScanCallbacks
 * Håndterer fundne Bluetooth LE enheder under scanning.
 * Hvis en enhed reklamerer med standard HID service (0x1812) eller indeholder
 * controller-navne (pg-, ipega, gamepad osv.), markeres den til forbindelse.
 */
class MyScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* advertisedDevice) override {
    std::string name = advertisedDevice->getName();
    std::string addr = advertisedDevice->getAddress().toString();
    
    if (name.length() > 0) {
      Serial.printf("[BLE Scan] Fandt enhed: '%s' [%s] (RSSI: %d)\n", name.c_str(), addr.c_str(), advertisedDevice->getRSSI());
    }

    bool isGamepad = false;
    // 0x1812 er Bluetooth-standarden for HID (Human Interface Device)
    if (advertisedDevice->isAdvertisingService(NimBLEUUID((uint16_t)0x1812))) {
      isGamepad = true;
    }
    
    String strName = String(name.c_str());
    strName.toLowerCase();
    if (strName.indexOf("gamepad") >= 0 || strName.indexOf("controller") >= 0 ||
        strName.indexOf("pg-") >= 0 || strName.indexOf("ipega") >= 0 ||
        strName.indexOf("pro") >= 0 || strName.indexOf("wireless") >= 0) {
      isGamepad = true;
    }

    if (isGamepad && !bleConnected && !bleDoConnect) {
      Serial.printf("\n>>> [BLE] GAMEPAD FUNDET: '%s'! Stopper scanning og forbinder...\n", name.c_str());
      NimBLEDevice::getScan()->stop(); // Stop scanning så radioen kan fokusere på forbindelsen
      bleTargetDevice = const_cast<NimBLEAdvertisedDevice*>(advertisedDevice);
      bleDoConnect = true; // Signalér til baggrundstråden (bleTask) om at forbinde
    }
  }
};

static MyScanCallbacks bleScanCallbacks;

/**
 * connectToBleGamepad()
 * Etablerer selve Bluetooth-forbindelsen, søger efter HID-servicen og
 * abonnerer på rapport-karakteristikkerne, så controlleren sender knaptryk.
 */
static void connectToBleGamepad()
{
  bleDoConnect = false;
  if (!bleTargetDevice) return;

  Serial.println("[BLE] Opretter forbindelse til Gamepad...");
  if (!pBleClient) {
    pBleClient = NimBLEDevice::createClient();
    pBleClient->setClientCallbacks(&bleClientCallbacks, false);
    pBleClient->setConnectionParams(12, 12, 0, 150); // Min interval, Max interval, Latency, Timeout (hurtig responstid)
  }

  if (!pBleClient->connect(bleTargetDevice)) {
    Serial.println("[BLE] Kunne ikke oprette forbindelse. Genoptager scanning...");
    NimBLEDevice::getScan()->start(0, false, true);
    return;
  }

  Serial.println("[BLE] Forbindelse etableret! Leder efter HID Service (0x1812)...");
  NimBLERemoteService* pHidService = pBleClient->getService(NimBLEUUID((uint16_t)0x1812));
  if (!pHidService) {
    Serial.println("[BLE] Fandt ikke 0x1812 service. Tjekker alle tilgaengelige services...");
    auto services = pBleClient->getServices(true);
    for (auto s : services) {
      Serial.printf("  Service: %s\n", s->getUUID().toString().c_str());
    }
  } else {
    Serial.println("[BLE] Fandt HID Service! Abonnerer paa Report-karakteristikker...");
    auto chars = pHidService->getCharacteristics(true);
    for (auto c : chars) {
      // Find karakteristiske værdier med Notify tilladelse (hvor knaptryk sendes ud)
      if (c->canNotify()) {
        Serial.printf("  Abonnerer paa Report Notify: %s\n", c->getUUID().toString().c_str());
        c->subscribe(true, bleReportNotifyCallback);
      }
    }
    Serial.println("[BLE] Klar! Din traadloese controller er aktiv i NES/Menu!");
  }
}

/**
 * bleTask()
 * FreeRTOS baggrundstråd, der kører på Core 0.
 * Dette sikrer, at Bluetooth-forbindelsesopkald ikke blokerer spillets 60 FPS grafik på Core 1.
 */
static void bleTask(void* param)
{
  while (true) {
    if (bleDoConnect) {
      connectToBleGamepad();
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// ====================================================================
// 2. CONTROLLER INITIALISERING (USB HOST & BLUETOOTH LE)
// ====================================================================
extern "C" void controller_init()
{
  static bool started = false;
  if (started) return;
  started = true;

  Serial.println("Initialiserer USB Host & Bluetooth Gamepad...");

  // --- A. USB HOST SETUP (ESP32-S3 nativ OTG port) ---
  usbHost.onDeviceConnected([](const EspUsbHostDeviceInfo &device) {
    Serial.printf("\n[USB] Gamepad forbundet! VID: 0x%04x, PID: 0x%04x\n", device.vid, device.pid);
  });

  usbHost.onDeviceDisconnected([](const EspUsbHostDeviceInfo &device) {
    Serial.println("\n[USB] Gamepad frakoblet.");
    u_btn_up = u_btn_down = u_btn_left = u_btn_right = false;
    u_btn_select = u_btn_start = u_btn_a = u_btn_b = false;
    u_btn_x = u_btn_y = false;
    update_nes_state();
  });

  // Dekodning af rå USB HID-pakker (især 0810:e501 SNES USB controllers)
  usbHost.onHIDInput([](const EspUsbHostHIDInput &input) {
    if (input.length < 3 || input.data == nullptr) return;

    // Gem rå HID-rapport for kalibreringsguiden
    if (input.length > 0) {
      s_usb_connected = true;
      if (!bleConnected) s_controller_name = "USB Controller";
      size_t copy_len = min(input.length, (size_t)32);
      memcpy(s_latest_raw, input.data, copy_len);
      s_latest_raw_len = copy_len;
      s_latest_raw_time = millis();
    }

    int offset = 0;
    if (input.length >= 7 && input.data[0] == 0x01) {
      offset = 1; // Spring Report-ID over hvis til stede
    }

    uint8_t x = input.data[offset + 0];
    uint8_t y = input.data[offset + 1];

    bool new_up = false, new_down = false, new_left = false, new_right = false;
    bool new_select = false, new_start = false, new_a = false, new_b = false;
    bool new_x = false, new_y = false;

    // Specifik afkodning for 0810:e501 USB SNES controller
    if (input.length > 3) {
      if (input.data[3] < 0x40) new_left = true;
      else if (input.data[3] > 0xC0) new_right = true;
    }
    if (input.length > 4) {
      if (input.data[4] < 0x40) new_up = true;
      else if (input.data[4] > 0xC0) new_down = true;
    }

    // Standard akser (0 = min, 128 = midte, 255 = max)
    if (x < 64) new_left = true;
    else if (x > 192) new_right = true;

    if (y < 64) new_up = true;
    else if (y > 192) new_down = true;

    // D-pad Hat Switch (hvis benyttet)
    if (input.length > (size_t)(offset + 4)) {
      uint8_t hat = input.data[offset + 4] & 0x0F;
      if (hat <= 7) {
        if (hat == 0 || hat == 1 || hat == 7) new_up = true;
        if (hat == 1 || hat == 2 || hat == 3) new_right = true;
        if (hat == 3 || hat == 4 || hat == 5) new_down = true;
        if (hat == 5 || hat == 6 || hat == 7) new_left = true;
      }
    }

    // Knapper (kombineres fra de efterfølgende bytes)
    uint32_t buttons = 0;
    if (input.length > (size_t)(offset + 4)) {
      buttons |= ((uint32_t)input.data[offset + 4] >> 4);
    }
    if (input.length > (size_t)(offset + 5)) {
      buttons |= ((uint32_t)input.data[offset + 5] << 4);
    }
    if (input.length > (size_t)(offset + 6)) {
      buttons |= ((uint32_t)input.data[offset + 6] << 12);
    }

    // Knapmapping: A, B, X, Y
    if (buttons & 0x0002) new_a = true;
    if (buttons & 0x0001) { new_a = true; new_x = true; }
    if (buttons & 0x0004) new_b = true;
    if (buttons & 0x0008) { new_b = true; new_y = true; }

    // Select og Start knapper
    if (buttons & (1 << 4) || buttons & (1 << 6) || buttons & (1 << 8) || buttons & (1 << 12)) new_select = true;
    if (buttons & (1 << 5) || buttons & (1 << 7) || buttons & (1 << 9) || buttons & (1 << 13)) new_start = true;

    // Alternativ direkte læsning for enkle USB-pads
    if (input.length > (size_t)(offset + 5)) {
      uint8_t b1 = input.data[offset + 5];
      if (b1 & 0x01) new_a = true;
      if (b1 & 0x02) new_b = true;
      if (b1 & 0x04) { new_b = true; new_x = true; }
      if (b1 & 0x08) { new_a = true; new_y = true; }
      if (b1 & 0x10) new_select = true;
      if (b1 & 0x20) new_start = true;
    }

    u_btn_up = new_up;
    u_btn_down = new_down;
    u_btn_left = new_left;
    u_btn_right = new_right;
    u_btn_select = new_select;
    u_btn_start = new_start;
    u_btn_a = new_a;
    u_btn_b = new_b;
    u_btn_x = new_x;
    u_btn_y = new_y;
    update_nes_state();
  });

  // Standard Gamepad callback (bruges af mere avancerede USB-gamepads med HID descriptors)
  usbHost.onGamepad([](const EspUsbHostGamepadEvent &event) {
    bool new_up = false, new_down = false, new_left = false, new_right = false;
    bool new_select = false, new_start = false, new_a = false, new_b = false;
    bool new_x = false, new_y = false;

    for (size_t i = 0; i < event.fieldCount; i++) {
      const EspUsbHostHIDFieldValue &f = event.fields[i];

      // Usage Page 0x01 = Generic Desktop Controls
      if (f.usagePage == 0x01) {
        if (f.usage == 0x30) { // X-akse
          int mid = (f.logicalMin + f.logicalMax) / 2;
          int deadzone = (f.logicalMax - f.logicalMin) / 4;
          if (f.value < (mid - deadzone)) new_left = true;
          else if (f.value > (mid + deadzone)) new_right = true;
        }
        else if (f.usage == 0x31) { // Y-akse
          int mid = (f.logicalMin + f.logicalMax) / 2;
          int deadzone = (f.logicalMax - f.logicalMin) / 4;
          if (f.value < (mid - deadzone)) new_up = true;
          else if (f.value > (mid + deadzone)) new_down = true;
        }
        else if (f.usage == 0x39) { // Hat switch (D-pad)
          int val = f.value - f.logicalMin;
          if (val == 0) new_up = true;
          else if (val == 1) { new_up = true; new_right = true; }
          else if (val == 2) new_right = true;
          else if (val == 3) { new_down = true; new_right = true; }
          else if (val == 4) new_down = true;
          else if (val == 5) { new_down = true; new_left = true; }
          else if (val == 6) new_left = true;
          else if (val == 7) { new_up = true; new_left = true; }
        }
      }
      // Usage Page 0x09 = Knapper
      else if (f.usagePage == 0x09) {
        if (f.value) {
          if (f.usage == 1 || f.usage == 4) new_a = true;
          else if (f.usage == 2 || f.usage == 3) new_b = true;
          else if (f.usage == 7 || f.usage == 9) new_select = true;
          else if (f.usage == 8 || f.usage == 10) new_start = true;
        }
      }
    }

    u_btn_up = new_up;
    u_btn_down = new_down;
    u_btn_left = new_left;
    u_btn_right = new_right;
    u_btn_select = new_select;
    u_btn_start = new_start;
    u_btn_a = new_a;
    u_btn_b = new_b;
    update_nes_state();
  });

  // Start USB Host stakken
  if (!usbHost.begin()) {
    Serial.printf("[USB] Fejl ved start af USB Host: %s\n", usbHost.lastErrorName());
  } else {
    Serial.println("[USB] USB Host koerer.");
  }

  // --- B. BLUETOOTH LE SETUP (NimBLE) ---
  Serial.println("[BLE] Starter NimBLE Bluetooth scanner...");
  NimBLEDevice::init("Retro-CRT-Console");
  NimBLEDevice::setSecurityAuth(true, true, true); // Slår automatisk parring og nøgle-udveksling til

  NimBLEScan* pScan = NimBLEDevice::getScan();
  pScan->setScanCallbacks(&bleScanCallbacks);
  pScan->setActiveScan(true);
  pScan->setInterval(97); // Scan interval (ms)
  pScan->setWindow(67);   // Scan lytte-vindue (ms)
  pScan->start(0, false, true); // 0 = scan vedvarende i baggrunden

  // Opret baggrundsopgave på Core 0 til BLE-forbindelser, så emulatoren ikke hakker
  xTaskCreatePinnedToCore(bleTask, "ble_task", 4096, nullptr, 1, nullptr, 0);

  // Nulstil eventuel forældet eller fejlbehæftet mapping ved opstart
  controller_reset_mapping();

  Serial.println("[BLE] Bluetooth scanner aktiv! Saet din traadloese controller i parringsmode.");
}

/**
 * controller_read_input()
 * Kaldes af Nofrendo NES-emulatoren og Dashboard-menuen ved hver eneste frame
 * for at læse den aktuelle tilstand af controlleren.
 * Returnerer en 32-bit værdi, hvor 0 = knap trykket ned.
 */
extern "C" uint32_t controller_read_input()
{
  return global_nes_pad;
}

bool controller_is_connected()
{
  return bleConnected || s_usb_connected;
}

String controller_get_name()
{
  if (bleConnected) return s_controller_name;
  if (s_usb_connected) return "USB Gamepad";
  return "Ingen controller";
}

bool controller_get_raw_report(uint8_t *buf, size_t &len, uint32_t &timestamp)
{
  if (s_latest_raw_len == 0) return false;
  memcpy(buf, s_latest_raw, s_latest_raw_len);
  len = s_latest_raw_len;
  timestamp = s_latest_raw_time;
  return true;
}

void controller_load_mapping()
{
  Preferences prefs;
  prefs.begin("gamepad", true);
  if (prefs.isKey("map")) {
    CustomGamepadMap loaded;
    size_t sz = prefs.getBytes("map", &loaded, sizeof(loaded));
    if (sz == sizeof(loaded) && loaded.magic == 0x43504144) {
      s_custom_map = loaded;
      s_has_custom_map = true;
      Serial.println("[CONTROLLER] Indlaeste gemt knapmapping fra Flash (NVS).");
    }
  }
  prefs.end();
}

void controller_save_mapping(const CustomGamepadMap &map)
{
  Preferences prefs;
  prefs.begin("gamepad", false);
  s_custom_map = map;
  s_custom_map.magic = 0x43504144; // "CPAD"
  prefs.putBytes("map", &s_custom_map, sizeof(s_custom_map));
  prefs.end();
  s_has_custom_map = true;
  Serial.println("[CONTROLLER] Ny knapmapping gemt permanent i Flash (NVS).");
}

void controller_reset_mapping()
{
  Preferences prefs;
  prefs.begin("gamepad", false);
  prefs.remove("map");
  prefs.end();
  s_has_custom_map = false;
  Serial.println("[CONTROLLER] Knapmapping nulstillet til fabriksstandard.");
}

bool controller_has_custom_mapping()
{
  return s_has_custom_map;
}
