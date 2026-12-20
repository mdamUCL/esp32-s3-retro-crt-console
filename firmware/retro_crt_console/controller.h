#pragma once
#include <Arduino.h>

/**
 * InputType
 * Angiver hvordan et knaptryk eller en akse er kodet i controllerens HID-rapport.
 */
enum InputType : uint8_t {
    INPUT_NONE = 0,
    INPUT_BUTTON_BIT, // Enkelt bit i en byte (fx bit 0, 1, 2...)
    INPUT_HAT_SWITCH, // D-pad Hat switch værdi (0..7)
    INPUT_AXIS_MIN,   // Analog akse under tærskel (< 64, dvs. op eller venstre)
    INPUT_AXIS_MAX    // Analog akse over tærskel (> 192, dvs. ned eller højre)
};

/**
 * ButtonBinding
 * Beskriver hvordan en enkelt knap aflæses fra rå HID bytes.
 */
struct ButtonBinding {
    uint8_t type;      // InputType
    uint8_t byte_idx;  // Byte-indeks i rapporten (0..31)
    uint8_t bit_mask;  // Bit-maske for knapper (fx 0x01, 0x02)
    uint8_t val;       // Værdi for Hat switch (fx 0=Op, 4=Ned osv.)
};

/**
 * CustomGamepadMap
 * Indeholder den fulde knapmapping for alle 8 NES-funktioner.
 */
struct CustomGamepadMap {
    uint32_t magic; // 0x43504144 ("CPAD")
    ButtonBinding up;
    ButtonBinding down;
    ButtonBinding left;
    ButtonBinding right;
    ButtonBinding a;
    ButtonBinding b;
    ButtonBinding select;
    ButtonBinding start;
};

// Initialisering og polling
extern "C" void controller_init();
extern "C" uint32_t controller_read_input();

// Forbindelsesstatus og enhedsnavn
bool controller_is_connected();
String controller_get_name();

// Rå HID-pakke til kalibreringsguiden
bool controller_get_raw_report(uint8_t *buf, size_t &len, uint32_t &timestamp);

// Håndtering af gemt mapping (NVS Flash)
void controller_load_mapping();
void controller_save_mapping(const CustomGamepadMap &map);
void controller_reset_mapping();
bool controller_has_custom_mapping();
