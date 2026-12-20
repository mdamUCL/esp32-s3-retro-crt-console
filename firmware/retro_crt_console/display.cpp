extern "C"
{
#include <nes/nes.h>
}

#include "hw_config.h"

#include <Arduino_GFX_Library.h>

/* M5Stack */
#if defined(ARDUINO_M5Stack_Core_ESP32) || defined(ARDUINO_M5STACK_FIRE)

#define TFT_BRIGHTNESS 255 /* 0 - 255 */
#define TFT_BL 32
Arduino_DataBus *bus = new Arduino_ESP32SPI(27 /* DC */, 14 /* CS */, SCK, MOSI, MISO);
Arduino_ILI9342 *gfx = new Arduino_ILI9342(bus, 33 /* RST */, 1 /* rotation */);

/* Odroid-Go */
#elif defined(ARDUINO_ODROID_ESP32)

#define TFT_BRIGHTNESS 191 /* 0 - 255 */
#define TFT_BL 14
Arduino_DataBus *bus = new Arduino_ESP32SPI(21 /* DC */, 5 /* CS */, SCK, MOSI, MISO);
Arduino_ILI9341 *gfx = new Arduino_ILI9341(bus, -1 /* RST */, 3 /* rotation */);

/* TTGO T-Watch */
#elif defined(ARDUINO_T) || defined(ARDUINO_TWATCH_BASE) || defined(ARDUINO_TWATCH_2020_V1) || defined(ARDUINO_TWATCH_2020_V2) // TTGO T-Watch

#define TFT_BRIGHTNESS 255 /* 0 - 255 */
#define TFT_BL 12
Arduino_DataBus *bus = new Arduino_ESP32SPI(27 /* DC */, 5 /* CS */, 18 /* SCK */, 19 /* MOSI */, -1 /* MISO */);
Arduino_ST7789 *gfx = new Arduino_ST7789(bus, -1 /* RST */, 1 /* rotation */, true /* IPS */, 240, 240, 0, 80);

/* custom hardware */
#else

#define TFT_BRIGHTNESS 128 /* 0 - 255 */

/* HX8357B */
// #define TFT_BL 27
// Arduino_DataBus *bus = new Arduino_ESP32SPI(-1 /* DC */, 5 /* CS */, 18 /* SCK */, 23 /* MOSI */, -1 /* MISO */);
// Arduino_TFT *gfx = new Arduino_HX8357B(bus, 33, 3 /* rotation */, true /* IPS */);

/* ST7789 ODROID Compatible pin connection */
// #define TFT_BL 14
// Arduino_DataBus *bus = new Arduino_ESP32SPI(21 /* DC */, 5 /* CS */, SCK, MOSI, MISO);
// Arduino_ST7789 *gfx = new Arduino_ST7789(bus, -1 /* RST */, 1 /* rotation */, true /* IPS */);

// TFT_BL is connected directly to 3V3
Arduino_DataBus *bus = new Arduino_ESP32SPI(8 /* DC */, 10 /* CS */, 12 /* SCK */, 11 /* MOSI */, 13 /* MISO */, FSPI, true /* shared */);
Arduino_ST7789 *gfx = new Arduino_ST7789(bus, 4 /* RST */, 5 /* rotation (180 grader vendt) */, false /* IPS (rette farver) */, 240, 296, 0, 0, 0, 24);

#endif /* custom hardware */

static int16_t w, h, frame_x, frame_y, frame_x_offset, frame_width, frame_height, frame_line_pixels;
static uint8_t x_map[480];
static uint16_t line_buf[480];
extern int16_t bg_color;
extern uint16_t myPalette[];

extern void display_begin()
{
    Serial.println("[DISPLAY] Starter display_begin()...");
    Serial.println("[DISPLAY] 1. Kalder bus->begin(40000000, SPI_MODE0) + gfx->begin()...");
    // Brug SPI_MODE0 i stedet for ST7789's standard SPI_MODE3 (JD9853 forventer MODE0 og samme idle-tilstand som SD-kortet!)
    bus->begin(40000000, SPI_MODE0);
    gfx->begin(GFX_SKIP_DATABUS_BEGIN);
    Serial.println("[DISPLAY] 2. Saetter MADCTL BGR...");
    // Skift fra RGB til BGR i MADCTL (0x36) så rød og blå ikke er byttet om på JD9853 (beholder rotation 5 = MX | MY | MV)
    bus->beginWrite();
    bus->writeC8D8(0x36, ST7789_MADCTL_MX | ST7789_MADCTL_MY | ST7789_MADCTL_MV | 0x08); // 0x08 = BGR-bit i MADCTL
    bus->endWrite();
    Serial.println("[DISPLAY] 3. Renser skaerm (fillScreen)...");
    bg_color = gfx->color565(24, 28, 24); // DARK DARK GREY
    gfx->fillScreen(bg_color);
    Serial.println("[DISPLAY] 4. display_begin() faerdig!");

#ifdef TFT_BL
    // turn display backlight on
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);
#endif
}

extern "C" void display_init()
{
    w = gfx->width();
    h = gfx->height();
    if (w < 480) // assume only 240x240, 296x240 or 320x240
    {
        if (w > NES_SCREEN_WIDTH)
        {
            // Stræk hele 256x240 NES-billedet vandret ud til skærmens fulde bredde (296 px) uden sorte kanter
            frame_x = 0;
            frame_x_offset = 0;
            frame_width = w;
            frame_height = NES_SCREEN_HEIGHT;
            frame_line_pixels = w;
            for (int16_t x = 0; x < w; x++)
            {
                x_map[x] = (uint8_t)(((int32_t)x * NES_SCREEN_WIDTH) / w);
            }
        }
        else
        {
            frame_x = 0;
            frame_x_offset = (NES_SCREEN_WIDTH - w) / 2;
            frame_width = w;
            frame_height = NES_SCREEN_HEIGHT;
            frame_line_pixels = frame_width;
        }
        frame_y = (gfx->height() - NES_SCREEN_HEIGHT) / 2;
    }
    else // assume 480x320
    {
        frame_x = 0;
        frame_y = 0;
        frame_x_offset = 8;
        frame_width = w;
        frame_height = h;
        frame_line_pixels = frame_width / 2;
    }
}

extern "C" void display_write_frame(const uint8_t *data[])
{
    gfx->startWrite();
    if (w < 480)
    {
        gfx->writeAddrWindow(frame_x, frame_y, frame_width, frame_height);
        if (w > NES_SCREEN_WIDTH)
        {
            for (int32_t i = 0; i < NES_SCREEN_HEIGHT; i++)
            {
                const uint8_t *src = data[i];
                for (int16_t x = 0; x < w; x++)
                {
                    line_buf[x] = myPalette[src[x_map[x]]];
                }
                gfx->writePixels(line_buf, w);
            }
        }
        else
        {
            for (int32_t i = 0; i < NES_SCREEN_HEIGHT; i++)
            {
                gfx->writeIndexedPixels((uint8_t *)(data[i] + frame_x_offset), myPalette, frame_line_pixels);
            }
        }
    }
    else
    {
        /* ST7796 480 x 320 resolution */

        /* Option 1:
         * crop 256 x 240 to 240 x 214
         * then scale up width x 2 and scale up height x 1.5
         * repeat a line for every 2 lines
         */
        // gfx->writeAddrWindow(frame_x, frame_y, frame_width, frame_height);
        // for (int16_t i = 10; i < (10 + 214); i++)
        // {
        //     gfx->writeIndexedPixelsDouble((uint8_t *)(data[i] + 8), myPalette, frame_line_pixels);
        //     if ((i % 2) == 1)
        //     {
        //         gfx->writeIndexedPixelsDouble((uint8_t *)(data[i] + 8), myPalette, frame_line_pixels);
        //     }
        // }

        /* Option 2:
         * crop 256 x 240 to 240 x 214
         * then scale up width x 2 and scale up height x 1.5
         * simply blank a line for every 2 lines
         */
        int16_t y = 0;
        for (int16_t i = 10; i < (10 + 214); i++)
        {
            gfx->writeAddrWindow(frame_x, y++, frame_width, 1);
            gfx->writeIndexedPixelsDouble((uint8_t *)(data[i] + 8), myPalette, frame_line_pixels);
            if ((i % 2) == 1)
            {
                y++; // blank line
            }
        }

        /* Option 3:
         * crop 256 x 240 to 240 x 240
         * then scale up width x 2 and scale up height x 1.33
         * repeat a line for every 3 lines
         */
        // gfx->writeAddrWindow(frame_x, frame_y, frame_width, frame_height);
        // for (int16_t i = 0; i < 240; i++)
        // {
        //     gfx->writeIndexedPixelsDouble((uint8_t *)(data[i] + 8), myPalette, frame_line_pixels);
        //     if ((i % 3) == 1)
        //     {
        //         gfx->writeIndexedPixelsDouble((uint8_t *)(data[i] + 8), myPalette, frame_line_pixels);
        //     }
        // }

        /* Option 4:
         * crop 256 x 240 to 240 x 240
         * then scale up width x 2 and scale up height x 1.33
         * simply blank a line for every 3 lines
         */
        // int16_t y = 0;
        // for (int16_t i = 0; i < 240; i++)
        // {
        //     gfx->writeAddrWindow(frame_x, y++, frame_width, 1);
        //     gfx->writeIndexedPixelsDouble((uint8_t *)(data[i] + 8), myPalette, frame_line_pixels);
        //     if ((i % 3) == 1)
        //     {
        //         y++; // blank line
        //     }
        // }
    }
    gfx->endWrite();
}

extern "C" void display_clear()
{
    gfx->fillScreen(bg_color);
}

extern "C" void display_draw_pause_menu(int sel, int slot, bool slot_exists, int volume_pct, const char *status_msg)
{
    const int boxX = 34;
    const int boxY = 20;
    const int boxW = 228;
    const int boxH = 200;

    // Baggrundsboks og ramme oven på det pausede spil
    gfx->fillRect(boxX, boxY, boxW, boxH, 0x0841);
    gfx->drawRect(boxX, boxY, boxW, boxH, 0xFFFF);
    gfx->drawRect(boxX + 1, boxY + 1, boxW - 2, boxH - 2, 0xD8A0);

    // Top-bjælke
    gfx->fillRect(boxX + 2, boxY + 2, boxW - 4, 24, 0x18C3);
    gfx->setTextSize(2);
    gfx->setTextColor(0xFFFF);
    const char *hdr = "SPIL-MENU";
    gfx->setCursor(boxX + (boxW - ((int)strlen(hdr) * 12)) / 2, boxY + 6);
    gfx->print(hdr);

    char slotBuf[36];
    snprintf(slotBuf, sizeof(slotBuf), "Slot: < %d > [%s]", slot, slot_exists ? "GEMT" : "Tom");
    char volBuf[32];
    snprintf(volBuf, sizeof(volBuf), "Lydstyrke: < %d%% >", volume_pct);

    const char *items[6] = {
        "Fortsaet spil",
        slotBuf,
        "Gem State",
        "Hent State",
        volBuf,
        "Afslut til hovedmenu"
    };

    for (int i = 0; i < 6; i++)
    {
        int iy = boxY + 32 + (i * 23);
        bool isSel = (i == sel);
        bool dimmed = (i == 3 && !slot_exists);

        uint16_t rowBg = isSel ? ((i == 5) ? 0xA000 : 0xD8A0) : 0x1082;
        uint16_t rowFg = isSel ? 0xFFFF : (dimmed ? 0x7BEF : 0xDEFB);

        gfx->fillRect(boxX + 10, iy, boxW - 20, 20, rowBg);
        gfx->drawRect(boxX + 10, iy, boxW - 20, 20, isSel ? 0xFFFF : 0x3186);

        gfx->setTextSize(1);
        gfx->setTextColor(rowFg);
        gfx->setCursor(boxX + 16, iy + 6);
        gfx->print(isSel ? "> " : "  ");
        gfx->print(items[i]);
    }

    // Status- eller hjælpelinje nederst i boksen
    gfx->fillRect(boxX + 8, boxY + boxH - 24, boxW - 16, 18, 0x0000);
    gfx->setTextSize(1);
    const char *msg = (status_msg && status_msg[0]) ? status_msg : "V/H: Skift   B: Tilbage";
    uint16_t msgColor = (status_msg && status_msg[0]) ? 0x07E0 : 0xCE59;
    gfx->setTextColor(msgColor);
    int mx = boxX + (boxW - ((int)strlen(msg) * 6)) / 2;
    if (mx < boxX + 10) mx = boxX + 10;
    gfx->setCursor(mx, boxY + boxH - 19);
    gfx->print(msg);
}
