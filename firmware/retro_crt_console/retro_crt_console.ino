/* ====================================================================
 * RETRO CRT KONSOL & MEDIEAFSPILLER (ESP32-S3 N16R8)
 * ====================================================================
 * Hardware opsætning:
 * - MCU: ESP32-S3 N16R8 (16MB Flash, 8MB PSRAM)
 * - Skærm: ST7789 / JD9853 IPS SPI display (deler SPI-bus med SD-kort)
 * - Lager: MicroSD-kort SPI modul (SCK=12, MISO=13, MOSI=11, SD_CS=9, TFT_CS=10)
 * - Controllers: Kablet USB HID (SNES controller) og Trådløs BLE (iPega PG-9083 m.fl.)
 *
 * Hovedfunktioner:
 * 1. Dashboard Hovedmenu (Vælg mellem NES spil, Videoer og USB-overførsel)
 * 2. NES Emulator (Nofrendo engine) med understøttelse af /roms mappen
 * 3. Videoafspiller (Hardware-accelereret MJPEG / AVI dekoder via esp32-s3 rom tjpgd)
 * 4. USB Mass Storage (MSC) tilstand: ESP32 virker som et USB-stik på PC'en,
 *    så du kan lægge spil og videoer direkte over på SD-kortet uden kortlæser.
 * ====================================================================
 */

#include <vector>
#include <Preferences.h>
#include <esp_wifi.h>
#include <esp_task_wdt.h>
#include <SD.h>
#include <SPI.h>

#include <Arduino_GFX_Library.h>
#include "USB.h"
#include "USBMSC.h"

// Inkluder ESP32 hardware JPEG-dekoder fra ROM
#if __has_include(<esp32s3/rom/tjpgd.h>)
#include <esp32s3/rom/tjpgd.h>
#elif __has_include(<esp32/rom/tjpgd.h>)
#include <esp32/rom/tjpgd.h>
#else
#include "rom/tjpgd.h"
#endif

#include "hw_config.h"
#include "controller.h"

// Eksterne funktioner fra Nofrendo NES-emulatoren og lyd-driveren
extern "C"
{
#include <nofrendo.h>
int osd_init_sound();
void sound_clear_dma();
void sound_play_pcm_mono16(const int16_t *samples, size_t count);
void sound_volume_up();
void sound_volume_down();
}

int16_t bg_color;
extern Arduino_TFT *gfx;
extern void display_begin();

// Gemmer indstillinger i flash-hukommelsen (NVS), f.eks. om vi skal boote i USB-drev tilstand
Preferences prefs;

// Pointer til USB Mass Storage objekt (initialiseres kun dynamisk i USB mode for at spare RAM)
USBMSC *msc = nullptr;

// Struktur til at holde information om fundne filer på SD-kortet
struct FileEntry {
    String displayName; // Filnavn vist på skærmen (fx "Super Mario.nes")
    String fullPath;    // Fuld sti på SD-kortet (fx "/fs/roms/Super Mario.nes")
};

static std::vector<FileEntry> fileList;
static const int ITEMS_PER_PAGE = 8;
static const int ITEM_HEIGHT = 22;
static const int LIST_START_Y = 46;

// ====================================================================
// 1. USB MASS STORAGE (MSC) LOGIK
// ====================================================================
static volatile bool host_ejected = false;

/**
 * msc_onRead()
 * Kaldes af computeren når den læser sektorer fra SD-kortet over USB.
 */
static int32_t msc_onRead(uint32_t lba, uint32_t offset, void* buffer, uint32_t bufsize)
{
    uint32_t sectors = bufsize / 512;
    uint8_t *buf = (uint8_t*)buffer;
    for (uint32_t i = 0; i < sectors; i++) {
        if (!SD.readRAW(buf + (i * 512), lba + i)) {
            return -1;
        }
    }
    return bufsize;
}

/**
 * msc_onWrite()
 * Kaldes af computeren når den skriver/kopierer filer over på SD-kortet via USB.
 */
static int32_t msc_onWrite(uint32_t lba, uint32_t offset, uint8_t* buffer, uint32_t bufsize)
{
    uint32_t sectors = bufsize / 512;
    for (uint32_t i = 0; i < sectors; i++) {
        if (!SD.writeRAW(buffer + (i * 512), lba + i)) {
            return -1;
        }
    }
    return bufsize;
}

/**
 * msc_onStartStop()
 * Kaldes når Windows/Mac sender kommando om at starte, stoppe eller "skubbe ud" (Eject) drevet.
 */
static bool msc_onStartStop(uint8_t power_condition, bool start, bool load_eject)
{
    Serial.printf("[USB MSC] StartStop: start=%d, eject=%d\n", start, load_eject);
    if (!start && load_eject) {
        host_ejected = true; // Brugeren trykkede "Skub ud" på PC'en
    }
    return true;
}

/**
 * runUsbMscMode()
 * Kører konsollen som et USB Mass Storage drev foran computeren.
 * Viser vejledning på skærmen og venter på, at brugeren:
 * 1. Skubber drevet ud på PC'en,
 * 2. Trykker på den fysiske BOOT-knap (GPIO 0), eller
 * 3. Trykker B / Start+A på en tilsluttet Bluetooth-controller.
 */
static void runUsbMscMode()
{
    Serial.println("\n[USB MSC] Starter USB Mass Storage Mode...");

    // Opret standardmapper på SD-kortet hvis de ikke findes endnu
    if (!SD.exists("/roms")) SD.mkdir("/roms");
    if (!SD.exists("/covers")) SD.mkdir("/covers");
    if (!SD.exists("/videos")) SD.mkdir("/videos");

    gfx->fillScreen(0x0000);
    gfx->fillRect(0, 0, gfx->width(), 28, 0x001F);
    gfx->setTextSize(2);
    gfx->setTextColor(0xFFFF);
    const char *usbTitle = "USB DISK MODE";
    gfx->setCursor((gfx->width() - ((int)strlen(usbTitle) * 12)) / 2, 6);
    gfx->print(usbTitle);

    gfx->setTextSize(1);
    gfx->setTextColor(0x07E0);
    gfx->setCursor(12, 40);
    gfx->println("FORBUNDET TIL PC!");

    gfx->setTextColor(0xFFFF);
    gfx->setCursor(12, 58);
    gfx->println("Mapper paa SD-kortet:");
    gfx->setTextColor(0x07FF); // Cyan
    gfx->setCursor(12, 72);
    gfx->println("  /roms   -> .nes spil");
    gfx->setCursor(12, 86);
    gfx->println("  /videos -> .avi videoer");

    gfx->fillRect(8, 110, 224, 82, 0x18C3);
    gfx->setTextColor(0xFFFF);
    gfx->setCursor(14, 116);
    gfx->println("FOR AT VENDE TILBAGE:");
    gfx->setTextColor(0xFFE0);
    gfx->setCursor(14, 130);
    gfx->println("1. \"Skub ud\" paa PC");
    gfx->setCursor(14, 144);
    gfx->println("2. Tryk BOOT-knap (GPIO 0)");
    gfx->setCursor(14, 158);
    gfx->println("3. Bluetooth: Start+A / B");

    msc = new USBMSC();
    msc->vendorID("ESP32-S3");
    msc->productID("Retro-Console");
    msc->productRevision("1.0");
    msc->onRead(msc_onRead);
    msc->onWrite(msc_onWrite);
    msc->onStartStop(msc_onStartStop);
    msc->mediaPresent(true);

    uint32_t totalSectors = (uint32_t)(SD.cardSize() / 512);
    msc->begin(totalSectors, 512);
    USB.begin();

    // Sæt BOOT-knappen (GPIO 0) op som fysisk genvej til at forlade USB Storage mode
    pinMode(0, INPUT_PULLUP);
    uint32_t btnHoldStart = 0;

    while (!host_ejected) {
        // Tjek om den fysiske BOOT-knap (GPIO 0) holdes nede i 0.5 sekunder
        if (digitalRead(0) == LOW) {
            if (btnHoldStart == 0) {
                btnHoldStart = millis();
            } else if (millis() - btnHoldStart > 500) {
                Serial.println("[USB MSC] Genvej aktiveret: BOOT-knap trykket! Afslutter USB Disk mode...");
                break;
            }
        } else {
            btnHoldStart = 0;
        }

        // Tjek om der er en Bluetooth-controller forbundet, og om Start + A holdes nede
        uint32_t pad = controller_read_input();
        bool start_pressed = ((pad & (1 << 5)) == 0);
        bool a_pressed     = ((pad & (1 << 6)) == 0);
        bool b_pressed     = ((pad & (1 << 7)) == 0);
        if ((start_pressed && a_pressed) || b_pressed) {
            Serial.println("[USB MSC] Genvej aktiveret: Traadloes controller! Afslutter USB Disk mode...");
            break;
        }

        delay(50);
    }

    gfx->fillScreen(0x0000);
    gfx->setTextSize(2);
    gfx->setTextColor(0x07E0);
    gfx->setCursor(20, 100);
    gfx->println("Genstarter...");
    gfx->setTextSize(1);
    gfx->setTextColor(0xFFFF);
    gfx->setCursor(20, 130);
    gfx->println("Forbind din controller igen!");

    // Nulstil USB MSC flaget i NVS flash, så den booter normalt i Hovedmenuen
    prefs.begin("nes_cfg", false);
    prefs.putBool("msc_mode", false);
    prefs.end();

    delay(1200);
    esp_restart();
}

/**
 * triggerUsbMscRestart()
 * Kaldes fra Hovedmenuen, når brugeren vælger "USB OVERFOERSEL".
 * Sætter en boot-flag i NVS og genstarter konsollen i USB Mass Storage tilstand.
 */
static void triggerUsbMscRestart()
{
    gfx->fillScreen(0x0000);
    gfx->fillRect(0, 0, gfx->width(), 28, 0xF800);
    gfx->setTextSize(2);
    gfx->setTextColor(0xFFFF);
    gfx->setCursor(18, 6);
    gfx->print("USB OVERFOERSEL");

    gfx->setTextSize(1);
    gfx->setTextColor(0xFFFF);
    gfx->setCursor(12, 50);
    gfx->println("1. Tag controlleren ud.");
    gfx->setCursor(12, 70);
    gfx->println("2. Forbind USB til PC'en.");

    gfx->setTextColor(0x07E0);
    gfx->setCursor(12, 110);
    gfx->println("Genstarter til USB-drev nu...");

    prefs.begin("nes_cfg", false);
    prefs.putBool("msc_mode", true);
    prefs.end();

    delay(2500);
    esp_restart();
}

// ====================================================================
// 2. MJPEG / AVI VIDEO AFSPILLER (ROM TJpgDec)
// ====================================================================
struct JpegDecodeCtx {
    const uint8_t *data;
    size_t size;
    size_t pos;
    uint16_t *frameBuf; // RGB565 billedbuffer i PSRAM
    int bufW;           // Buffer bredde (296 til video, 160 til cover)
    int bufH;           // Buffer højde (240 til video, 144 til cover)
    int offsetX;        // Vandret centrering på skærmen (kan være negativ ved crop)
    int offsetY;        // Lodret centrering på skærmen
    bool upscale2x;     // 2x opskalering til små videoer (f.eks. 160x120 -> 320x240)
};

/**
 * tjpgd_input_cb()
 * Callback funktion til TJpgDec: Leverer JPEG-bytes fra RAM til dekoderen.
 */
static UINT tjpgd_input_cb(JDEC *jd, BYTE *buff, UINT ndata)
{
    JpegDecodeCtx *ctx = (JpegDecodeCtx *)jd->device;
    size_t rem = ctx->size - ctx->pos;
    if (ndata > rem) ndata = rem;
    if (ndata > 0) {
        if (buff) {
            memcpy(buff, ctx->data + ctx->pos, ndata);
        }
        ctx->pos += ndata;
    }
    return ndata;
}

/**
 * tjpgd_output_cb()
 * Callback funktion til TJpgDec: Modtager færdigdekodede pixel-blokke fra TJpgDec
 * og konverterer dem fra RGB888 til RGB565 i skærmbufferen.
 */
static UINT tjpgd_output_cb(JDEC *jd, void *bitmap, JRECT *rect)
{
    JpegDecodeCtx *ctx = (JpegDecodeCtx *)jd->device;
    uint8_t *src = (uint8_t *)bitmap;
    int w = rect->right - rect->left + 1;
    int h = rect->bottom - rect->top + 1;
    int bw = (ctx->bufW > 0) ? ctx->bufW : 296;
    int bh = (ctx->bufH > 0) ? ctx->bufH : 240;

    if (!ctx->upscale2x) {
        int x0 = rect->left + ctx->offsetX;
        int y0 = rect->top + ctx->offsetY;
        for (int y = 0; y < h; y++) {
            int dy = y0 + y;
            if (dy < 0 || dy >= bh) {
                src += (w * 3);
                continue;
            }
            uint16_t *dstRow = ctx->frameBuf + (dy * bw);
            for (int x = 0; x < w; x++) {
                int dx = x0 + x;
                uint8_t r = src[0];
                uint8_t g = src[1];
                uint8_t b = src[2];
                src += 3;
                if (dx >= 0 && dx < bw) {
                    dstRow[dx] = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
                }
            }
        }
    } else {
        int x0 = (rect->left * 2) + ctx->offsetX;
        int y0 = (rect->top * 2) + ctx->offsetY;
        for (int y = 0; y < h; y++) {
            int dy0 = y0 + (y * 2);
            int dy1 = dy0 + 1;
            for (int x = 0; x < w; x++) {
                uint8_t r = src[0];
                uint8_t g = src[1];
                uint8_t b = src[2];
                src += 3;
                uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
                int dx0 = x0 + (x * 2);
                int dx1 = dx0 + 1;
                if (dy0 >= 0 && dy0 < bh) {
                    uint16_t *row0 = ctx->frameBuf + (dy0 * bw);
                    if (dx0 >= 0 && dx0 < bw) row0[dx0] = c;
                    if (dx1 >= 0 && dx1 < bw) row0[dx1] = c;
                }
                if (dy1 >= 0 && dy1 < bh) {
                    uint16_t *row1 = ctx->frameBuf + (dy1 * bw);
                    if (dx0 >= 0 && dx0 < bw) row1[dx0] = c;
                    if (dx1 >= 0 && dx1 < bw) row1[dx1] = c;
                }
            }
        }
    }
    return 1;
}

/**
 * readNextJpegFrame()
 * Hurtig blok-baseret scanner, der gennemsøger videofilen (.avi eller .mjpeg)
 * efter næste JPEG-billede via startmarkør (0xFF 0xD8) og slutmarkør (0xFF 0xD9).
 * Dette gør afspilleren uafhængig af specifikke AVI-stream chunks.
 */
static int readNextJpegFrame(File &f, uint8_t *jpgBuf, size_t maxBufSize)
{
    static uint8_t readChunk[2048];
    bool inFrame = false;
    size_t jpgIdx = 0;
    uint8_t prevByte = 0;

    while (f.available()) {
        size_t posBeforeRead = f.position();
        int n = f.read(readChunk, sizeof(readChunk));
        if (n <= 0) break;

        for (int i = 0; i < n; i++) {
            uint8_t b = readChunk[i];

            if (!inFrame) {
                // Find JPEG Start-of-Image (0xFF 0xD8)
                if (prevByte == 0xFF && b == 0xD8) {
                    inFrame = true;
                    jpgBuf[0] = 0xFF;
                    jpgBuf[1] = 0xD8;
                    jpgIdx = 2;
                }
                prevByte = b;
            } else {
                if (jpgIdx < maxBufSize) {
                    jpgBuf[jpgIdx++] = b;
                } else {
                    inFrame = false;
                    jpgIdx = 0;
                    prevByte = 0;
                    continue;
                }

                // Tjek for JPEG End-of-Image (0xFF 0xD9)
                if (jpgIdx >= 4 && jpgBuf[jpgIdx - 2] == 0xFF && jpgBuf[jpgIdx - 1] == 0xD9) {
                    size_t nextPos = posBeforeRead + i + 1;
                    f.seek(nextPos);
                    return (int)jpgIdx;
                }
            }
        }
    }
    return 0;
}

/**
 * playVideoFile()
 * Åbner og afspiller en videofil fra SD-kortet med ca. 24-26 FPS.
 * Understøtter Pause (A/Start), Stop (B eller Start+A) og automatisk centrering.
 */
static void playVideoFile(const String &sdPath)
{
    File vFile = SD.open(sdPath.c_str(), FILE_READ);
    if (!vFile) {
        Serial.printf("[VIDEO] Kunne ikke aabne: %s\n", sdPath.c_str());
        return;
    }

    Serial.printf("[VIDEO] Afspiller: %s (%u bytes)\n", sdPath.c_str(), vFile.size());

    // Allokér buffere i PSRAM for at have rigeligt med plads
    const size_t MAX_JPG_SIZE = 128 * 1024;
    const size_t MAX_PCM_BYTES = 8192;
    uint8_t *jpgBuf = (uint8_t *)heap_caps_malloc(MAX_JPG_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    uint16_t *frameBuf = (uint16_t *)heap_caps_malloc(296 * 240 * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    int16_t *pcmBuf = (int16_t *)heap_caps_malloc(MAX_PCM_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    uint8_t *workBuf = (uint8_t *)heap_caps_malloc(8192, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);

    if (!jpgBuf || !frameBuf || !pcmBuf || !workBuf) {
        Serial.println("[VIDEO] Fejl: Ikke nok RAM til video-buffere!");
        if (jpgBuf) free(jpgBuf);
        if (frameBuf) free(frameBuf);
        if (pcmBuf) free(pcmBuf);
        if (workBuf) free(workBuf);
        vFile.close();
        return;
    }

    // Initialiser I2S-lyd til videoafspilning
    osd_init_sound();

    // Tjek om filen bruger E32V-format eller standard RIFF AVI (med MJPEG + PCM S16 LE lyd)
    bool isE32V = false;
    bool isRiffAvi = false;
    bool aviHasPcm = false;
    uint16_t aviChannels = 1;
    uint32_t aviSampleRate = 22050;
    uint16_t aviBits = 16;
    uint32_t aviMicroSecPerFrame = 40000; // Standard 25 FPS (40.000 us)
    uint32_t aviMoviEnd = vFile.size();
    uint32_t frameIntervalMs = 38;
    uint8_t hdr[16] = {0};
    if (vFile.size() >= 16 && vFile.read(hdr, 16) == 16) {
        if (hdr[0] == 'E' && hdr[1] == '3' && hdr[2] == '2' && hdr[3] == 'V') {
            isE32V = true;
            uint16_t fps = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);
            if (fps > 0 && fps <= 60) {
                frameIntervalMs = 1000 / fps;
                aviMicroSecPerFrame = 1000000UL / fps;
            }
            Serial.printf("[VIDEO] E32V format med lyd fundet (%u FPS)!\n", fps);
        } else if (hdr[0] == 'R' && hdr[1] == 'I' && hdr[2] == 'F' && hdr[3] == 'F' &&
                   hdr[8] == 'A' && hdr[9] == 'V' && hdr[10] == 'I' && hdr[11] == ' ') {
            // Scan de første 64 KB af RIFF AVI headeren (efter JUNK-padding) for FPS (avih), lydformat (auds -> strf) og 'movi'-listen
            vFile.seek(0);
            size_t scanLen = vFile.read(jpgBuf, 65536);
            size_t moviStart = 0;
            for (size_t i = 0; i + 32 < scanLen; i++) {
                if (jpgBuf[i] == 'a' && jpgBuf[i+1] == 'v' && jpgBuf[i+2] == 'i' && jpgBuf[i+3] == 'h') {
                    uint32_t us = (uint32_t)jpgBuf[i+8] | ((uint32_t)jpgBuf[i+9] << 8) |
                                  ((uint32_t)jpgBuf[i+10] << 16) | ((uint32_t)jpgBuf[i+11] << 24);
                    if (us >= 10000 && us <= 200000) {
                        aviMicroSecPerFrame = us;
                        frameIntervalMs = us / 1000;
                    }
                }
                if (jpgBuf[i] == 'a' && jpgBuf[i+1] == 'u' && jpgBuf[i+2] == 'd' && jpgBuf[i+3] == 's') {
                    for (size_t j = i + 4; j + 24 < scanLen && j < i + 256; j++) {
                        if (jpgBuf[j] == 's' && jpgBuf[j+1] == 't' && jpgBuf[j+2] == 'r' && jpgBuf[j+3] == 'f') {
                            uint16_t fmtTag = (uint16_t)jpgBuf[j+8] | ((uint16_t)jpgBuf[j+9] << 8);
                            aviChannels     = (uint16_t)jpgBuf[j+10] | ((uint16_t)jpgBuf[j+11] << 8);
                            aviSampleRate   = (uint32_t)jpgBuf[j+12] | ((uint32_t)jpgBuf[j+13] << 8) |
                                              ((uint32_t)jpgBuf[j+14] << 16) | ((uint32_t)jpgBuf[j+15] << 24);
                            aviBits         = (uint16_t)jpgBuf[j+22] | ((uint16_t)jpgBuf[j+23] << 8);
                            if (fmtTag == 1 && (aviBits == 16 || aviBits == 8) && aviChannels >= 1 && aviChannels <= 2 && aviSampleRate >= 4000) {
                                aviHasPcm = true;
                                Serial.printf("[VIDEO] RIFF AVI PCM-lyd fundet: %u Hz, %u-bit, %u ch\n", aviSampleRate, aviBits, aviChannels);
                            }
                            break;
                        }
                    }
                }
                if (jpgBuf[i] == 'L' && jpgBuf[i+1] == 'I' && jpgBuf[i+2] == 'S' && jpgBuf[i+3] == 'T' &&
                    jpgBuf[i+8] == 'm' && jpgBuf[i+9] == 'o' && jpgBuf[i+10] == 'v' && jpgBuf[i+11] == 'i') {
                    uint32_t listSize = (uint32_t)jpgBuf[i+4] | ((uint32_t)jpgBuf[i+5] << 8) |
                                        ((uint32_t)jpgBuf[i+6] << 16) | ((uint32_t)jpgBuf[i+7] << 24);
                    moviStart = i + 12;
                    if (listSize > 4 && (i + 8 + listSize) <= vFile.size()) {
                        aviMoviEnd = i + 8 + listSize;
                    }
                    break;
                }
            }
            if (moviStart > 0 && aviHasPcm) {
                isRiffAvi = true;
                vFile.seek(moviStart);
            } else {
                vFile.seek(0);
            }
        } else {
            vFile.seek(0);
        }
    } else {
        vFile.seek(0);
    }

    memset(frameBuf, 0, 296 * 240 * sizeof(uint16_t));
    gfx->fillScreen(0x0000);

    bool paused = false;
    uint32_t lastBtnTime = millis();
    uint32_t lastVolTime = 0;
    uint32_t frameCount = 0;
    uint32_t videoStreamFrames = 0;
    uint64_t totalAudioSamples = 0;
    uint32_t playStartMs = 0;

    JDEC jdec;
    JpegDecodeCtx ctx;
    ctx.frameBuf = frameBuf;
    ctx.bufW = 296;
    ctx.bufH = 240;

    delay(250);

    // Hovedløkke til afspilning af videoframes (og lyd)
    while (vFile.available()) {
        uint32_t pad = controller_read_input();
        bool btnUp    = !(pad & (1 << 0));
        bool btnDown  = !(pad & (1 << 1));
        bool btnStart = !(pad & (1 << 5));
        bool btnA     = !(pad & (1 << 6));
        bool btnB     = !(pad & (1 << 7));
        bool btnX     = !(pad & (1 << 10));
        bool btnY     = !(pad & (1 << 11));

        uint32_t now = millis();

        // Volumenkontrol under video: Start + X/Op = Op, Start + Y/Ned = Ned
        if (btnStart && (btnX || btnUp) && (now - lastVolTime > 160)) {
            sound_volume_up();
            lastVolTime = now;
        } else if (btnStart && (btnY || btnDown) && (now - lastVolTime > 160)) {
            sound_volume_down();
            lastVolTime = now;
        }

        // Tryk B eller Start+A for at afslutte videoen og gå tilbage til listen
        if (btnB || (btnStart && btnA && !btnX && !btnY)) {
            Serial.println("[VIDEO] Stoppet af bruger.");
            break;
        }

        // Tryk A (uden Start) for at pause/genoptage
        if (now - lastBtnTime > 250) {
            if (btnA && !btnStart) {
                paused = !paused;
                lastBtnTime = now;
                if (paused) {
                    sound_clear_dma();
                    gfx->fillRect(103, 105, 90, 28, 0x0000);
                    gfx->drawRect(103, 105, 90, 28, 0xFFFF);
                    gfx->setTextSize(2);
                    gfx->setTextColor(0xFFE0);
                    gfx->setCursor(114, 111);
                    gfx->print("PAUSE");
                } else if (playStartMs > 0) {
                    // Resynkronisér lyd-uret efter pause
                    uint32_t audioTimeMs = (uint32_t)((totalAudioSamples * 1000ULL) / 22050ULL);
                    playStartMs = millis() - audioTimeMs;
                }
            }
        }

        if (paused) {
            delay(20);
            continue;
        }

        uint32_t frameStart = millis();
        int frameLen = 0;

        if (isE32V) {
            // Læs AUD0 / VID0 pakker indtil vi har næste videobillede OG mindst 85 ms lyd i I2S DMA-bufferen
            while (vFile.available() >= 8) {
                uint8_t pktHdr[8];
                if (vFile.read(pktHdr, 8) != 8) break;
                uint32_t pktLen = (uint32_t)pktHdr[4] |
                                  ((uint32_t)pktHdr[5] << 8) |
                                  ((uint32_t)pktHdr[6] << 16) |
                                  ((uint32_t)pktHdr[7] << 24);

                if (pktHdr[0] == 'A' && pktHdr[1] == 'U' && pktHdr[2] == 'D' && pktHdr[3] == '0') {
                    if (playStartMs == 0) playStartMs = millis();
                    size_t toRead = (pktLen <= MAX_PCM_BYTES) ? pktLen : MAX_PCM_BYTES;
                    if (toRead > 0) {
                        int got = vFile.read((uint8_t *)pcmBuf, toRead);
                        if (got > 1) {
                            size_t samples = got / 2;
                            sound_play_pcm_mono16(pcmBuf, samples);
                            totalAudioSamples += samples;
                        }
                    }
                    if (pktLen > toRead) {
                        vFile.seek(vFile.position() + (pktLen - toRead));
                    }
                } else if (pktHdr[0] == 'V' && pktHdr[1] == 'I' && pktHdr[2] == 'D' && pktHdr[3] == '0') {
                    videoStreamFrames++;
                    bool skipFrame = false;
                    if (playStartMs > 0 && totalAudioSamples > 0) {
                        uint32_t audioTimeMs = (uint32_t)((totalAudioSamples * 1000ULL) / 22050ULL);
                        uint32_t wallElapsedMs = millis() - playStartMs;
                        if (wallElapsedMs > audioTimeMs) {
                            playStartMs = millis() - audioTimeMs;
                            wallElapsedMs = audioTimeMs;
                        }
                        int32_t bufferedAudioMs = (int32_t)audioTimeMs - (int32_t)wallElapsedMs;
                        uint32_t videoTimeMs = (uint32_t)(((uint64_t)videoStreamFrames * aviMicroSecPerFrame) / 1000ULL);
                        // Hvis der er mindre end 85 ms lyd i I2S DMA-bufferen (eller videoen er bagud ift. realtid),
                        // springer vi dette billede over så vi straks kan fylde mere lyd i bufferen!
                        if (bufferedAudioMs < 85 || (videoTimeMs + 25 < wallElapsedMs)) {
                            skipFrame = true;
                        }
                    }

                    if (!skipFrame && pktLen > 0 && pktLen <= MAX_JPG_SIZE) {
                        frameLen = vFile.read(jpgBuf, pktLen);
                        break;
                    } else {
                        vFile.seek(vFile.position() + pktLen);
                        continue;
                    }
                } else {
                    // Ukendt pakke -> stop
                    break;
                }
            }
        } else if (isRiffAvi) {
            // Læs standard RIFF AVI chunks ('00dc'/'00db' = MJPEG video, '01wb'/'00wb' = PCM S16 LE lyd)
            while (vFile.available() >= 8 && vFile.position() < aviMoviEnd) {
                uint8_t ck[8];
                if (vFile.read(ck, 8) != 8) break;
                uint32_t ckLen = (uint32_t)ck[4] | ((uint32_t)ck[5] << 8) |
                                 ((uint32_t)ck[6] << 16) | ((uint32_t)ck[7] << 24);
                uint32_t padByte = ckLen & 1;

                if (ck[0] == 'L' && ck[1] == 'I' && ck[2] == 'S' && ck[3] == 'T') {
                    // Spring 4-byte list-type (f.eks. 'rec ') over og læs de indre chunks
                    vFile.seek(vFile.position() + 4);
                    continue;
                }
                if (ck[0] == 'i' && ck[1] == 'd' && ck[2] == 'x' && ck[3] == '1') {
                    break; // Slut på movi-stream
                }

                bool isAudioCk = (ck[2] == 'w' && ck[3] == 'b');
                bool isVideoCk = (ck[2] == 'd' && (ck[3] == 'c' || ck[3] == 'b'));

                if (isAudioCk && aviHasPcm && ckLen > 0) {
                    if (playStartMs == 0) playStartMs = millis();
                    uint32_t rem = ckLen;

                    // Lynhurtig direkte vej når lyden allerede er 22050 Hz 16-bit Mono (fra vores ffmpeg-kommando!)
                    if (aviSampleRate == 22050 && aviBits == 16 && aviChannels == 1) {
                        while (rem > 0) {
                            size_t toRead = (rem <= MAX_PCM_BYTES) ? rem : MAX_PCM_BYTES;
                            int got = vFile.read((uint8_t *)pcmBuf, toRead);
                            if (got <= 0) break;
                            rem -= got;
                            size_t samples = got / 2;
                            if (samples > 0) {
                                sound_play_pcm_mono16(pcmBuf, samples);
                                totalAudioSamples += samples;
                            }
                        }
                    } else {
                        int16_t outMono[1024];
                        while (rem > 0) {
                            size_t toRead = (rem <= 1024) ? rem : 1024;
                            int got = vFile.read((uint8_t *)pcmBuf, toRead);
                            if (got <= 0) break;
                            rem -= got;

                            // Konverter/resample til 22050 Hz 16-bit mono
                            size_t bytesPerFrame = (aviBits / 8) * aviChannels;
                            size_t inFrames = got / bytesPerFrame;
                            size_t outFrames = (inFrames * 22050) / aviSampleRate;
                            if (outFrames > 1024) outFrames = 1024;

                            const uint8_t *rawIn = (const uint8_t *)pcmBuf;
                            for (size_t o = 0; o < outFrames; o++) {
                                size_t srcIdx = (o * aviSampleRate) / 22050;
                                if (srcIdx >= inFrames) srcIdx = inFrames - 1;
                                int32_t sample = 0;
                                if (aviBits == 16) {
                                    const int16_t *s16 = (const int16_t *)(rawIn + srcIdx * bytesPerFrame);
                                    sample = (aviChannels == 2) ? (((int32_t)s16[0] + (int32_t)s16[1]) / 2) : s16[0];
                                } else {
                                    const uint8_t *u8 = rawIn + srcIdx * bytesPerFrame;
                                    sample = ((int32_t)u8[0] - 128) << 8;
                                }
                                outMono[o] = (int16_t)sample;
                            }
                            if (outFrames > 0) {
                                sound_play_pcm_mono16(outMono, outFrames);
                                totalAudioSamples += outFrames;
                            }
                        }
                    }
                    if (padByte) vFile.seek(vFile.position() + 1);
                } else if (isVideoCk) {
                    videoStreamFrames++;
                    bool skipFrame = false;
                    if (playStartMs > 0 && totalAudioSamples > 0) {
                        uint32_t audioTimeMs = (uint32_t)((totalAudioSamples * 1000ULL) / 22050ULL);
                        uint32_t wallElapsedMs = millis() - playStartMs;
                        if (wallElapsedMs > audioTimeMs) {
                            playStartMs = millis() - audioTimeMs;
                            wallElapsedMs = audioTimeMs;
                        }
                        int32_t bufferedAudioMs = (int32_t)audioTimeMs - (int32_t)wallElapsedMs;
                        uint32_t videoTimeMs = (uint32_t)(((uint64_t)videoStreamFrames * aviMicroSecPerFrame) / 1000ULL);
                        // Sikr at der altid ligger mindst 85 ms lyd i I2S DMA-bufferen før vi bruger ~60 ms på at tegne et billede!
                        if (bufferedAudioMs < 85 || (videoTimeMs + 25 < wallElapsedMs)) {
                            skipFrame = true;
                        }
                    }

                    if (!skipFrame && ckLen > 0 && ckLen <= MAX_JPG_SIZE) {
                        frameLen = vFile.read(jpgBuf, ckLen);
                        if (padByte) vFile.seek(vFile.position() + 1);
                        if (frameLen > 0) break; // Vi fandt et videobillede og har rigeligt med lyd i bufferen!
                    } else {
                        // Spring dette videobillede over så vi straks kan læse næste lyd-chunk!
                        vFile.seek(vFile.position() + ckLen + padByte);
                        continue;
                    }
                } else {
                    vFile.seek(vFile.position() + ckLen + padByte);
                }
            }
        } else {
            frameLen = readNextJpegFrame(vFile, jpgBuf, MAX_JPG_SIZE);
        }

        if (frameLen <= 0) {
            Serial.printf("[VIDEO] Slut paa stream. Fandt i alt %u frames.\n", frameCount);
            if (frameCount == 0) {
                gfx->fillScreen(0x0000);
                gfx->setTextSize(1);
                gfx->setTextColor(0xF800);
                gfx->setCursor(10, 80);
                gfx->println("Ingen MJPEG frames fundet!");
                gfx->setTextColor(0xFFFF);
                gfx->setCursor(10, 105);
                gfx->println("Filen skal vaere kodet");
                gfx->setCursor(10, 120);
                gfx->println("med MJPEG codec.");
                delay(2500);
            }
            break;
        }

        ctx.data = jpgBuf;
        ctx.size = frameLen;
        ctx.pos = 0;

        // Dekoder JPEG billedet med ESP32 ROM hardware-dekoder
        JRESULT res = jd_prepare(&jdec, tjpgd_input_cb, workBuf, 8192, &ctx);
        if (res == JDR_OK) {
            frameCount++;
            if (frameCount == 1) {
                Serial.printf("[VIDEO] Foerste frame: %ux%u (%d bytes)\n", jdec.width, jdec.height, frameLen);
            }
            BYTE scale = 0;
            if (jdec.width > 768) scale = 2;
            else if (jdec.width > 384) scale = 1;

            int scaledW = jdec.width >> scale;
            int scaledH = jdec.height >> scale;
            ctx.upscale2x = (scaledW <= 180 && scaledH <= 135);
            int finalW = ctx.upscale2x ? (scaledW * 2) : scaledW;
            int finalH = ctx.upscale2x ? (scaledH * 2) : scaledH;

            // Centrér (eller beskær 320->296) så billedet fylder hele 296x240 skærmen uden store margener
            ctx.offsetX = (296 - finalW) / 2;
            ctx.offsetY = (240 - finalH) / 2;

            jd_decomp(&jdec, tjpgd_output_cb, scale);
            gfx->draw16bitRGBBitmap(0, 0, frameBuf, 296, 240);
        } else {
            Serial.printf("[VIDEO] jd_prepare fejl: %d (len=%d)\n", res, frameLen);
        }

        // Tidsstyring (hvis E32V eller RIFF AVI med PCM-lyd styrer I2S DMA selv takten, ellers brug frameIntervalMs)
        if (!isE32V && !isRiffAvi) {
            uint32_t elapsed = millis() - frameStart;
            if (elapsed < frameIntervalMs) {
                delay(frameIntervalMs - elapsed);
            } else {
                delay(1);
            }
        }
    }

    sound_clear_dma();
    free(jpgBuf);
    free(frameBuf);
    free(pcmBuf);
    free(workBuf);
    vFile.close();
}

// ====================================================================
// 3. FIL-SCANNER (SPIL OG VIDEOER)
// ====================================================================

/**
 * scanDirectoryForExt()
 * Gennemsøger en mappe på SD-kortet for filer med en specifik endelse (fx .nes eller .avi)
 * og tilføjer dem til den globale fil-liste.
 */
static void scanDirectoryForExt(const char *dirPath, const char *ext1, const char *ext2, bool useFsRootPrefix)
{
    File dir = SD.open(dirPath);
    if (!dir || !dir.isDirectory()) return;

    File file = dir.openNextFile();
    while (file) {
        if (!file.isDirectory()) {
            const char *name = file.name();
            int len = strlen(name);
            bool match = false;
            if (len >= 4 && strcasecmp(name + len - 4, ext1) == 0) match = true;
            if (ext2 && len >= (int)strlen(ext2) && strcasecmp(name + len - strlen(ext2), ext2) == 0) match = true;

            if (match) {
                FileEntry entry;
                String dName = String(name);
                int slashPos = dName.lastIndexOf('/');
                if (slashPos >= 0) dName = dName.substring(slashPos + 1);

                entry.displayName = dName;

                String subPath = String(dirPath);
                if (!subPath.endsWith("/")) subPath += "/";
                subPath += dName;

                if (useFsRootPrefix) {
                    entry.fullPath = String(FSROOT) + subPath;
                } else {
                    entry.fullPath = subPath;
                }

                fileList.push_back(entry);
            }
        }
        file = dir.openNextFile();
    }
    dir.close();
}

/**
 * scanFiles()
 * Kalder scanDirectoryForExt for enten NES spil (.nes i /roms og /)
 * eller videoer (.avi/.mjpeg i /videos og /).
 */
static void scanFiles(bool isGames)
{
    fileList.clear();
    if (isGames) {
        scanDirectoryForExt("/roms", ".nes", nullptr, true);
        scanDirectoryForExt("/", ".nes", nullptr, true);
    } else {
        scanDirectoryForExt("/videos", ".avi", ".mjpeg", false);
        scanDirectoryForExt("/", ".avi", ".mjpeg", false);
    }
}

// ====================================================================
// 4. HOVEDMENU (DASHBOARD) & NAVIGATION
// ====================================================================

/**
 * drawDashboard()
 * Tegner startskærmen med de 4 hovedmuligheder: SPIL, VIDEOER, INDSTIL CONTROLLER og USB OVERFØRSEL.
 */
static void drawDashboard(int selected)
{
    gfx->fillScreen(0x0000);

    // Top banner
    gfx->fillRect(0, 0, gfx->width(), 30, 0x18C3);
    gfx->setTextSize(2);
    gfx->setTextColor(0xFFFF);
    const char *mainTitle = "RETRO KONSOL";
    int titleX = (gfx->width() - ((int)strlen(mainTitle) * 12)) / 2;
    gfx->setCursor(titleX, 7);
    gfx->print(mainTitle);

    const char *labels[4] = {
        "SPIL (NES)",
        "VIDEOER",
        "INDSTIL CONTROLLER",
        "USB OVERFOERSEL"
    };
    const uint16_t colors[4] = {
        0xD8A0, // NES Rød
        0x03EF, // Bio Blå/Cyan
        0xFD20, // Orange
        0x04A0  // USB Grøn
    };

    for (int i = 0; i < 4; i++) {
        int y = 38 + (i * 44);
        bool isSel = (i == selected);
        int boxW = gfx->width() - 28;

        if (isSel) {
            gfx->fillRect(14, y, boxW, 36, colors[i]);
            gfx->drawRect(12, y - 2, boxW + 4, 40, 0xFFFF);
            gfx->setTextColor(0xFFFF);
        } else {
            gfx->fillRect(14, y, boxW, 36, 0x1082);
            gfx->drawRect(14, y, boxW, 36, 0x4208);
            gfx->setTextColor(0xBDF7);
        }

        gfx->setTextSize(2);
        gfx->setCursor(22, y + 10);
        if (isSel) gfx->print("> ");
        else       gfx->print("  ");

        gfx->setTextSize(1);
        gfx->setCursor(46, y + 14);
        gfx->print(labels[i]);
    }

    gfx->setTextSize(1);
    gfx->setTextColor(0x7BEF);
    const char *footer = "Vaelg: Op/Ned/BOOT  OK: A/Start";
    int footerX = (gfx->width() - ((int)strlen(footer) * 6)) / 2;
    gfx->setCursor(footerX, 222);
    gfx->print(footer);
}

/**
 * drawListHeader()
 * Tegner overskrift for spillisten eller videolisten.
 */
static void drawListHeader(const char *title)
{
    gfx->fillScreen(0x0000);
    gfx->fillRect(0, 0, gfx->width(), 26, 0x18C3);
    gfx->setTextSize(2);
    gfx->setTextColor(0xFFFF);
    int titleX = (gfx->width() - ((int)strlen(title) * 12)) / 2;
    if (titleX < 14) titleX = 14;
    gfx->setCursor(titleX, 6);
    gfx->print(title);

    gfx->fillRect(0, 26, gfx->width(), 16, 0x0841);
    gfx->setTextSize(1);
    gfx->setTextColor(0xCE59);
    const char *sub = "A/Start: Aabn   B: Tilbage";
    int subX = (gfx->width() - ((int)strlen(sub) * 6)) / 2;
    gfx->setCursor(subX, 30);
    gfx->print(sub);
}

/**
 * drawFileList()
 * Viser en side (8 emner) af de fundne filer på skærmen med scroll-funktion.
 */
static void drawFileList(int selectedIdx, int pageOffset, uint16_t highlightColor)
{
    for (int i = 0; i < ITEMS_PER_PAGE; i++) {
        int itemIdx = pageOffset + i;
        int y = LIST_START_Y + (i * ITEM_HEIGHT);

        if (itemIdx < (int)fileList.size()) {
            bool isSelected = (itemIdx == selectedIdx);
            if (isSelected) {
                gfx->fillRect(2, y, gfx->width() - 4, ITEM_HEIGHT - 2, highlightColor);
                gfx->setTextColor(0xFFFF);
            } else {
                gfx->fillRect(2, y, gfx->width() - 4, ITEM_HEIGHT - 2, 0x0000);
                gfx->setTextColor(0xDEFB);
            }

            gfx->setTextSize(1);
            gfx->setCursor(8, y + 6);
            gfx->print(isSelected ? "> " : "  ");

            String name = fileList[itemIdx].displayName;
            if (name.length() > 38) {
                name = name.substring(0, 35) + "...";
            }
            gfx->print(name);
        } else {
            gfx->fillRect(0, y, gfx->width(), ITEM_HEIGHT, 0x0000);
        }
    }
}

/**
 * getCleanGameTitle()
 * Fjerner .nes-endelsen fra et filnavn så spillet vises med en ren titel.
 */
static String getCleanGameTitle(const String &displayName)
{
    int dotPos = displayName.lastIndexOf('.');
    if (dotPos > 0) {
        return displayName.substring(0, dotPos);
    }
    return displayName;
}

/**
 * findGameCoverPath()
 * Leder efter et tilhørende .jpg / .jpeg coverbillede med samme navn som spillet
 * i både /roms, /covers og roden af SD-kortet.
 */
static String findGameCoverPath(const String &baseName)
{
    const char *dirs[3] = { "/roms/", "/covers/", "/" };
    const char *exts[4] = { ".jpg", ".JPG", ".jpeg", ".JPEG" };
    for (int d = 0; d < 3; d++) {
        for (int e = 0; e < 4; e++) {
            String candidate = String(dirs[d]) + baseName + String(exts[e]);
            if (SD.exists(candidate.c_str())) {
                return candidate;
            }
        }
    }
    return "";
}

/**
 * drawFallbackNesCartridge()
 * Tegner en grafisk retro NES-spilkassette med spillets navn på etiketten,
 * når der ikke ligger en .jpg coverfil til spillet på SD-kortet.
 */
static void drawFallbackNesCartridge(int cx, int cy, int cw, int ch, const String &baseName, int gameIdx)
{
    // Mørk baggrund i cover-rammen
    gfx->fillRect(cx, cy, cw, ch, 0x0841);

    // Klassiske NES-etiket-farver (Guld, NES Rød, Mega Man Blå, Lilla, Orange)
    const uint16_t accentColors[5] = { 0xFEA0, 0xD8A0, 0x03EF, 0x981F, 0xFD20 };
    uint16_t accent = accentColors[gameIdx % 5];

    // Ydre NES-kassette plastik-skal (124 x 130 px centreret i 160x144 boksen)
    int cartX = cx + (cw - 124) / 2;
    int cartY = cy + 7;
    int cartW = 124;
    int cartH = 130;

    // Kassette hovedform (NES lysegrå/mellemgrå med 3D-kant)
    gfx->fillRect(cartX, cartY, cartW, cartH - 8, 0x9CF3);
    gfx->drawRect(cartX, cartY, cartW, cartH - 8, 0xDEFB);
    // Nederste stik-indsnit på NES-kassetten
    gfx->fillRect(cartX + 10, cartY + cartH - 8, cartW - 20, 8, 0x73AE);
    gfx->drawRect(cartX + 10, cartY + cartH - 8, cartW - 20, 8, 0x4208);

    // Venstre rille-greb på NES-kassetten
    int gripX = cartX + 8;
    gfx->fillRect(gripX, cartY + 4, 16, cartH - 18, 0x73AE);
    for (int ry = cartY + 10; ry < cartY + cartH - 18; ry += 7) {
        gfx->fillRect(gripX + 2, ry, 12, 3, 0x4208);
    }

    // Selve spiletiketten (højre/midterste del af kassetten)
    int lblX = cartX + 30;
    int lblY = cartY + 4;
    int lblW = 86;
    int lblH = 98;
    gfx->fillRect(lblX, lblY, lblW, lblH, 0x1082);
    gfx->drawRect(lblX, lblY, lblW, lblH, 0xFFFF);

    // Farvet top-banner på etiketten
    gfx->fillRect(lblX + 1, lblY + 1, lblW - 2, 18, accent);
    gfx->setTextSize(1);
    gfx->setTextColor(0x0000);
    gfx->setCursor(lblX + 8, lblY + 6);
    gfx->print("NINTENDO NES");

    // Udskriv spillets titel ombrudt på op til 4 linjer (maks 12 tegn pr. linje)
    gfx->setTextColor(0xFFFF);
    String rem = baseName;
    rem.trim();
    int lineY = lblY + 28;
    for (int line = 0; line < 4 && rem.length() > 0; line++) {
        String part;
        if ((int)rem.length() <= 12) {
            part = rem;
            rem = "";
        } else {
            int splitAt = rem.lastIndexOf(' ', 12);
            if (splitAt <= 0) splitAt = 12;
            part = rem.substring(0, splitAt);
            rem = rem.substring(splitAt);
            rem.trim();
        }
        int px = lblX + (lblW - ((int)part.length() * 6)) / 2;
        if (px < lblX + 3) px = lblX + 3;
        gfx->setCursor(px, lineY);
        gfx->print(part);
        lineY += 13;
    }

    // Lille gyldent "Seal of Quality" mærke nederst til højre på etiketten
    gfx->fillCircle(lblX + lblW - 14, lblY + lblH - 12, 6, 0xFEA0);
    gfx->drawCircle(lblX + lblW - 14, lblY + lblH - 12, 6, 0xFFFF);
}

/**
 * drawGameCoverOrCartridge()
 * Indlæser og afkoder spillets .jpg-cover til den 160x144 karrusel-ramme.
 * Hvis filen ikke findes eller fejler, tegnes fallback NES-kassetten.
 */
static void drawGameCoverOrCartridge(int cx, int cy, int cw, int ch, const String &baseName, int gameIdx)
{
    String coverPath = findGameCoverPath(baseName);
    if (coverPath.length() > 0) {
        File cFile = SD.open(coverPath.c_str(), FILE_READ);
        if (cFile && cFile.size() > 0 && cFile.size() <= 131072) {
            size_t fSize = cFile.size();
            uint8_t *jpgBuf = (uint8_t *)heap_caps_malloc(fSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            uint16_t *coverBuf = (uint16_t *)heap_caps_malloc(cw * ch * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            uint8_t *workBuf = (uint8_t *)heap_caps_malloc(8192, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);

            if (jpgBuf && coverBuf && workBuf) {
                int got = cFile.read(jpgBuf, fSize);
                cFile.close();
                digitalWrite(9, HIGH);

                if (got == (int)fSize) {
                    memset(coverBuf, 0, cw * ch * sizeof(uint16_t));
                    JDEC jdec;
                    JpegDecodeCtx ctx;
                    ctx.data = jpgBuf;
                    ctx.size = fSize;
                    ctx.pos = 0;
                    ctx.frameBuf = coverBuf;
                    ctx.bufW = cw;
                    ctx.bufH = ch;

                    if (jd_prepare(&jdec, tjpgd_input_cb, workBuf, 8192, &ctx) == JDR_OK) {
                        BYTE scale = 0;
                        if (jdec.width > 640 || jdec.height > 576) scale = 3;
                        else if (jdec.width > 320 || jdec.height > 288) scale = 2;
                        else if (jdec.width > 200 || jdec.height > 180) scale = 1;

                        int scaledW = jdec.width >> scale;
                        int scaledH = jdec.height >> scale;
                        ctx.upscale2x = (scaledW <= 80 && scaledH <= 72);
                        int finalW = ctx.upscale2x ? (scaledW * 2) : scaledW;
                        int finalH = ctx.upscale2x ? (scaledH * 2) : scaledH;

                        ctx.offsetX = (cw - finalW) / 2;
                        ctx.offsetY = (ch - finalH) / 2;

                        jd_decomp(&jdec, tjpgd_output_cb, scale);
                        gfx->draw16bitRGBBitmap(cx, cy, coverBuf, cw, ch);

                        free(jpgBuf);
                        free(coverBuf);
                        free(workBuf);
                        return;
                    }
                }
            }
            if (jpgBuf) free(jpgBuf);
            if (coverBuf) free(coverBuf);
            if (workBuf) free(workBuf);
        }
        if (cFile) cFile.close();
        digitalWrite(9, HIGH);
    }

    // Fallback: Tegn flot retro NES-kassette med spillets navn
    drawFallbackNesCartridge(cx, cy, cw, ch, baseName, gameIdx);
}

/**
 * drawGameCarouselScreen()
 * Tegner hele cover-karrusellen med top-banner, side-pile, coverbillede (160x144) og spiltitel.
 */
static void drawGameCarouselScreen(int selectedIdx, bool fullRedraw)
{
    const int COVER_W = 160;
    const int COVER_H = 144;
    const int COVER_X = (gfx->width() - COVER_W) / 2; // X = 68
    const int COVER_Y = 30;
    int total = (int)fileList.size();

    if (fullRedraw) {
        gfx->fillScreen(0x0000);

        // Top-banner
        gfx->fillRect(0, 0, gfx->width(), 24, 0x18C3);
        gfx->setTextSize(2);
        gfx->setTextColor(0xFFFF);
        const char *hdrTitle = "NES SPIL";
        gfx->setCursor((gfx->width() - ((int)strlen(hdrTitle) * 12)) / 2, 4);
        gfx->print(hdrTitle);

        // Venstre og højre karrusel-pile + antydning af nabokort hvis der er flere spil
        if (total > 1) {
            // Antydning af forrige og næste cover-kort i siderne
            gfx->fillRect(COVER_X - 18, COVER_Y + 14, 12, COVER_H - 28, 0x1082);
            gfx->drawRect(COVER_X - 18, COVER_Y + 14, 12, COVER_H - 28, 0x4208);
            gfx->fillRect(COVER_X + COVER_W + 6, COVER_Y + 14, 12, COVER_H - 28, 0x1082);
            gfx->drawRect(COVER_X + COVER_W + 6, COVER_Y + 14, 12, COVER_H - 28, 0x4208);

            // Store gule '<' og '>' pile
            gfx->setTextSize(3);
            gfx->setTextColor(0xFFE0);
            gfx->setCursor(20, COVER_Y + (COVER_H / 2) - 12);
            gfx->print("<");
            gfx->setCursor(gfx->width() - 38, COVER_Y + (COVER_H / 2) - 12);
            gfx->print(">");
        }

        // Dobbelt fremhævet ramme omkring det valgte cover i midten
        gfx->drawRect(COVER_X - 3, COVER_Y - 3, COVER_W + 6, COVER_H + 6, 0xD8A0);
        gfx->drawRect(COVER_X - 2, COVER_Y - 2, COVER_W + 4, COVER_H + 4, 0xFFFF);

        // Bund-hjælpetekst (centreret væk fra de buede hjørner)
        gfx->setTextSize(1);
        gfx->setTextColor(0x7BEF);
        const char *helpTxt = "< / >: Skift   A/Start: Spil   B: Menu";
        gfx->setCursor((gfx->width() - ((int)strlen(helpTxt) * 6)) / 2, 222);
        gfx->print(helpTxt);
    }

    // Opdatér tæller i top-banneret (f.eks. "1/5")
    gfx->fillRect(gfx->width() - 62, 4, 52, 16, 0x18C3);
    gfx->setTextSize(1);
    gfx->setTextColor(0xFFE0);
    char cntBuf[16];
    snprintf(cntBuf, sizeof(cntBuf), "%d/%d", selectedIdx + 1, total);
    gfx->setCursor(gfx->width() - 14 - ((int)strlen(cntBuf) * 6), 8);
    gfx->print(cntBuf);

    // Tegn selve coverbilledet (eller retro NES-kassetten) i midten
    String cleanTitle = getCleanGameTitle(fileList[selectedIdx].displayName);
    drawGameCoverOrCartridge(COVER_X, COVER_Y, COVER_W, COVER_H, cleanTitle, selectedIdx);

    // Tegn spiltitel-bjælke lige under coveret (Y = 180..204)
    int pillX = 18;
    int pillY = 182;
    int pillW = gfx->width() - 36;
    int pillH = 22;
    gfx->fillRect(pillX, pillY, pillW, pillH, 0x1082);
    gfx->drawRect(pillX, pillY, pillW, pillH, 0xD8A0);

    String shownTitle = cleanTitle;
    if (shownTitle.length() > 38) {
        shownTitle = shownTitle.substring(0, 35) + "...";
    }
    gfx->setTextSize(1);
    gfx->setTextColor(0xFFFF);
    int tx = (gfx->width() - ((int)shownTitle.length() * 6)) / 2;
    if (tx < pillX + 4) tx = pillX + 4;
    gfx->setCursor(tx, pillY + 7);
    gfx->print(shownTitle);
}

/**
 * showGameCoverCarousel()
 * Kører cover-karrusellen til SPIL (NES) menuen.
 */
static String showGameCoverCarousel()
{
    int selectedIdx = 0;
    int total = (int)fileList.size();

    drawGameCarouselScreen(selectedIdx, true);

    delay(220);
    uint32_t lastInputTime = millis();
    static uint32_t bootSubStart = 0;
    static bool bootSubDown = false;

    while (true) {
        uint32_t pad = controller_read_input();
        bool up    = !(pad & (1 << 0));
        bool down  = !(pad & (1 << 1));
        bool left  = !(pad & (1 << 2));
        bool right = !(pad & (1 << 3));
        bool start = !(pad & (1 << 5));
        bool a     = !(pad & (1 << 6));
        bool b     = !(pad & (1 << 7));

        // Fysisk BOOT-knap som backup
        if (digitalRead(0) == LOW) {
            if (!bootSubDown) {
                bootSubDown = true;
                bootSubStart = millis();
            }
        } else {
            if (bootSubDown) {
                uint32_t dur = millis() - bootSubStart;
                bootSubDown = false;
                if (dur > 1600) {
                    b = true;
                } else if (dur > 600) {
                    a = true;
                } else if (dur > 30) {
                    right = true;
                }
            }
        }

        uint32_t now = millis();
        if (now - lastInputTime > 180) {
            if (b) {
                return ""; // Tilbage til hovedmenu
            } else if ((left || up) && total > 1) {
                selectedIdx = (selectedIdx - 1 + total) % total;
                drawGameCarouselScreen(selectedIdx, false);
                lastInputTime = now;
            } else if ((right || down) && total > 1) {
                selectedIdx = (selectedIdx + 1) % total;
                drawGameCarouselScreen(selectedIdx, false);
                lastInputTime = now;
            } else if (a || start) {
                return fileList[selectedIdx].fullPath;
            }
        }
        delay(15);
    }
}

/**
 * showSubMenu()
 * Viser cover-karrusellen for SPIL (NES) eller tekstlisten for VIDEOER.
 * Returnerer den fulde sti til filen, eller "" hvis brugeren fortryder.
 */
static String showSubMenu(bool isGames)
{
    scanFiles(isGames);
    const char *title = isGames ? "NES SPILLISTE" : "VIDEO AF-SPILLER";
    uint16_t color = isGames ? 0xD8A0 : 0x03EF;

    // Hvis mappen er tom, vises hjælpetekst
    if (fileList.empty()) {
        drawListHeader(title);
        gfx->setTextSize(1);
        gfx->setTextColor(0xF800);
        gfx->setCursor(16, 90);
        if (isGames) {
            gfx->println("Ingen .nes spil fundet!");
            gfx->setTextColor(0xFFFF);
            gfx->setCursor(16, 115);
            gfx->println("Laeg .nes filer i /roms");
        } else {
            gfx->println("Ingen .avi videoer fundet!");
            gfx->setTextColor(0xFFFF);
            gfx->setCursor(16, 115);
            gfx->println("Laeg .avi filer i /videos");
        }
        gfx->setTextColor(0xFFE0);
        gfx->setCursor(16, 155);
        gfx->println("Tryk B for at gaa tilbage.");

        delay(250);
        while (true) {
            uint32_t pad = controller_read_input();
            if (!(pad & (1 << 7))) return ""; // B knap
            delay(20);
        }
    }

    // Brug den nye Cover-Karrusel når brugeren er i SPIL (NES)-menuen!
    if (isGames) {
        return showGameCoverCarousel();
    }

    int selectedIdx = 0;
    int pageOffset = 0;
    int total = fileList.size();

    drawListHeader(title);
    drawFileList(selectedIdx, pageOffset, color);

    delay(250);
    uint32_t lastInputTime = millis();
    static uint32_t bootSubStart = 0;
    static bool bootSubDown = false;

    while (true) {
        uint32_t pad = controller_read_input();
        bool up    = !(pad & (1 << 0));
        bool down  = !(pad & (1 << 1));
        bool start = !(pad & (1 << 5));
        bool a     = !(pad & (1 << 6));
        bool b     = !(pad & (1 << 7));

        // BOOT-knap backup-navigation i spillisten
        if (digitalRead(0) == LOW) {
            if (!bootSubDown) {
                bootSubDown = true;
                bootSubStart = millis();
            }
        } else {
            if (bootSubDown) {
                uint32_t dur = millis() - bootSubStart;
                bootSubDown = false;
                if (dur > 1600) {
                    b = true; // Meget langt tryk = Tilbage
                } else if (dur > 600) {
                    a = true; // Langt tryk = Start spil
                } else if (dur > 30) {
                    down = true; // Kort tryk = Næste spil
                }
            }
        }

        uint32_t now = millis();
        if (now - lastInputTime > 180) {
            if (b) {
                return ""; // Gå tilbage til Dashboard
            }
            else if (up) {
                if (selectedIdx > 0) {
                    selectedIdx--;
                    if (selectedIdx < pageOffset) pageOffset = selectedIdx;
                    drawFileList(selectedIdx, pageOffset, color);
                    lastInputTime = now;
                }
            }
            else if (down) {
                if (selectedIdx < total - 1) {
                    selectedIdx++;
                    if (selectedIdx >= pageOffset + ITEMS_PER_PAGE) {
                        pageOffset = selectedIdx - ITEMS_PER_PAGE + 1;
                    }
                    drawFileList(selectedIdx, pageOffset, color);
                    lastInputTime = now;
                }
            }
            else if (a || start) {
                return fileList[selectedIdx].fullPath;
            }
        }
        delay(15);
    }
}

// ====================================================================
// CONTROLLER OPSÆTNING & KNAP-GUIDE
// ====================================================================
static void runControllerSetupWizard()
{
    gfx->fillScreen(0x0000);

    // Header
    gfx->fillRect(0, 0, gfx->width(), 28, 0xFD20);
    gfx->setTextSize(2);
    gfx->setTextColor(0x0000);
    gfx->setCursor(20, 6);
    gfx->print("KNAP-GUIDE");

    // Vent på at controller er forbundet hvis ikke allerede
    if (!controller_is_connected()) {
        gfx->setTextSize(1);
        gfx->setTextColor(0xF800);
        gfx->setCursor(16, 60);
        gfx->print("Venter paa controller...");
        gfx->setTextColor(0xBDF7);
        gfx->setCursor(16, 80);
        gfx->print("Saet gamepad i parringsmode");
        gfx->setCursor(16, 100);
        gfx->print("eller saet USB-stikket i.");
        gfx->setTextColor(0x7BEF);
        gfx->setCursor(16, 210);
        gfx->print("Hold BOOT for at afbryde");

        while (!controller_is_connected()) {
            if (digitalRead(0) == LOW) {
                delay(200);
                return;
            }
            delay(50);
        }
    }

    // Controller forbundet - vis neutral baseline info
    gfx->fillScreen(0x0000);
    gfx->fillRect(0, 0, gfx->width(), 28, 0xFD20);
    gfx->setTextSize(2);
    gfx->setTextColor(0x0000);
    gfx->setCursor(20, 6);
    gfx->print("KNAP-GUIDE");

    gfx->setTextSize(1);
    gfx->setTextColor(0xFFFF);
    gfx->setCursor(16, 42);
    gfx->print("Enhed: ");
    gfx->setTextColor(0x07E0);
    gfx->println(controller_get_name());

    gfx->fillRect(10, 64, 220, 115, 0x1082);
    gfx->drawRect(10, 64, 220, 115, 0x4208);
    gfx->setTextSize(2);
    gfx->setTextColor(0xFD20);
    gfx->setCursor(22, 80);
    gfx->print("SLIP ALLE");
    gfx->setCursor(22, 105);
    gfx->print("KNAPPER!");

    gfx->setTextSize(1);
    gfx->setTextColor(0xCE79);
    gfx->setCursor(22, 138);
    gfx->print("Finder neutral tilstand...");

    // Saml baseline
    delay(600);
    uint8_t baseline[32] = {0};
    size_t base_len = 0;
    uint32_t base_ts = 0;
    uint32_t wait_start = millis();
    while (millis() - wait_start < 1200) {
        if (controller_get_raw_report(baseline, base_len, base_ts)) {
            break;
        }
        delay(20);
    }

    if (base_len == 0) {
        base_len = 10;
        baseline[0] = 0x80; baseline[1] = 0x80; baseline[2] = 0x80; baseline[3] = 0x80;
        baseline[4] = 0xFF;
    }

    const char *btn_names[8] = {
        "D-PAD OP",
        "D-PAD NED",
        "D-PAD VENSTRE",
        "D-PAD HOEJRE",
        "A KNAP",
        "B KNAP",
        "SELECT",
        "START"
    };

    CustomGamepadMap new_map;
    memset(&new_map, 0, sizeof(new_map));
    new_map.magic = 0x43504144; // "CPAD"

    ButtonBinding *bind_targets[8] = {
        &new_map.up,
        &new_map.down,
        &new_map.left,
        &new_map.right,
        &new_map.a,
        &new_map.b,
        &new_map.select,
        &new_map.start
    };

    for (int step = 0; step < 8; step++) {
        gfx->fillScreen(0x0000);

        // Header
        gfx->fillRect(0, 0, gfx->width(), 28, 0xFD20);
        gfx->setTextSize(2);
        gfx->setTextColor(0x0000);
        gfx->setCursor(20, 6);
        gfx->print("KNAP-GUIDE");

        // Enhedsnavn
        gfx->setTextSize(1);
        gfx->setTextColor(0xCE79);
        gfx->setCursor(16, 36);
        gfx->printf("Controller: %s", controller_get_name().c_str());

        // Trin kort
        gfx->fillRect(10, 52, gfx->width() - 20, 130, 0x1082);
        gfx->drawRect(10, 52, gfx->width() - 20, 130, 0x4208);

        gfx->setTextSize(1);
        gfx->setTextColor(0x07E0);
        gfx->setCursor(20, 64);
        gfx->printf("TRIN %d AF 8", step + 1);

        gfx->setTextSize(2);
        gfx->setTextColor(0xFFFF);
        gfx->setCursor(20, 88);
        gfx->print(btn_names[step]);

        gfx->setTextSize(1);
        gfx->setTextColor(0xBDF7);
        gfx->setCursor(20, 130);
        gfx->print("Tryk og hold knappen nede");

        gfx->setTextColor(0x7BEF);
        gfx->setCursor(16, 218);
        gfx->print("Hold BOOT for at afbryde");

        ButtonBinding detected = {INPUT_NONE, 0, 0, 0};
        uint8_t curr[32] = {0};
        size_t curr_len = 0;
        uint32_t curr_ts = 0;

        // Lyt efter knaptryk
        while (detected.type == INPUT_NONE) {
            if (digitalRead(0) == LOW) {
                delay(200);
                return; // Afbrudt af brugeren
            }

            if (controller_get_raw_report(curr, curr_len, curr_ts)) {
                for (size_t b = 0; b < curr_len && b < base_len; b++) {
                    uint8_t c = curr[b];
                    uint8_t base = baseline[b];
                    if (c == base) continue;

                    // 1. Hat Switch
                    if ((base == 0xFF || base == 0x0F || base == 8) && (c <= 7)) {
                        detected.type = INPUT_HAT_SWITCH;
                        detected.byte_idx = b;
                        detected.val = c;
                        break;
                    }

                    // 2. Analog akse
                    if (base >= 0x70 && base <= 0x90) {
                        if (c < 0x40) {
                            detected.type = INPUT_AXIS_MIN;
                            detected.byte_idx = b;
                            detected.val = 64;
                            break;
                        } else if (c > 0xC0) {
                            detected.type = INPUT_AXIS_MAX;
                            detected.byte_idx = b;
                            detected.val = 192;
                            break;
                        }
                    }

                    // 3. Digital knap bit
                    uint8_t diff = c ^ base;
                    if (diff != 0) {
                        uint8_t pressed_bit = diff & c;
                        if (pressed_bit == 0) pressed_bit = diff;
                        detected.type = INPUT_BUTTON_BIT;
                        detected.byte_idx = b;
                        detected.bit_mask = pressed_bit;
                        break;
                    }
                }
            }
            delay(15);
        }

        // Tildel fundne knap
        *bind_targets[step] = detected;

        // Vis bekræftelse
        gfx->fillRect(20, 146, 200, 26, 0x03E0);
        gfx->drawRect(20, 146, 200, 26, 0x07E0);
        gfx->setTextSize(1);
        gfx->setTextColor(0xFFFF);
        gfx->setCursor(32, 154);
        gfx->print("OK! SLIP KNAPPEN NU");

        // Vent på at knappen slippes
        uint32_t rel_start = millis();
        while (millis() - rel_start < 3000) {
            if (controller_get_raw_report(curr, curr_len, curr_ts)) {
                bool is_neutral = true;
                for (size_t b = 0; b < curr_len && b < base_len; b++) {
                    if (curr[b] != baseline[b]) {
                        is_neutral = false;
                        break;
                    }
                }
                if (is_neutral) break;
            }
            delay(20);
        }
        delay(150);
    }

    // Gem mapping permanent i NVS Flash
    controller_save_mapping(new_map);

    gfx->fillScreen(0x0000);
    gfx->fillRect(10, 50, 220, 140, 0x0320);
    gfx->drawRect(10, 50, 220, 140, 0x07E0);
    gfx->setTextSize(2);
    gfx->setTextColor(0xFFFF);
    gfx->setCursor(34, 76);
    gfx->print("FULDFOERT!");

    gfx->setTextSize(1);
    gfx->setTextColor(0x07E0);
    gfx->setCursor(24, 110);
    gfx->print("Alle 8 knapper er mappet!");

    gfx->setTextColor(0xCE79);
    gfx->setCursor(24, 134);
    gfx->print("Gemt permanent i NVS Flash.");
    gfx->setCursor(24, 154);
    gfx->print("Vender tilbage til menu...");
    delay(2000);
}

static void runControllerSetupMenu()
{
    int menuSel = 0;
    const char *items[3] = {
        "Start knap-guide",
        "Nulstil til standard",
        "Tilbage til menu"
    };

    auto drawSetupMenu = [&](int sel) {
        gfx->fillScreen(0x0000);
        
        // Header
        gfx->fillRect(0, 0, gfx->width(), 28, 0xFD20);
        gfx->setTextSize(2);
        gfx->setTextColor(0x0000);
        const char *setupTitle = "CONTROLLER SETUP";
        gfx->setCursor((gfx->width() - ((int)strlen(setupTitle) * 12)) / 2, 6);
        gfx->print(setupTitle);

        // Status boks
        gfx->fillRect(8, 34, 224, 38, 0x18C3);
        gfx->drawRect(8, 34, 224, 38, 0x4208);
        gfx->setTextSize(1);
        gfx->setTextColor(0xFFFF);
        gfx->setCursor(14, 40);
        gfx->print("Forbundet: ");
        gfx->setTextColor(controller_is_connected() ? 0x07E0 : 0xF800);
        gfx->print(controller_get_name());

        gfx->setTextColor(0xFFFF);
        gfx->setCursor(14, 54);
        gfx->print("Profil:    ");
        gfx->setTextColor(controller_has_custom_mapping() ? 0x07E0 : 0xCE79);
        gfx->print(controller_has_custom_mapping() ? "Brugerdefineret (NVS)" : "Fabriksstandard");

        // Menupunkter
        for (int i = 0; i < 3; i++) {
            int y = 82 + (i * 38);
            bool isSel = (i == sel);

            if (isSel) {
                gfx->fillRect(14, y, 212, 32, 0xFD20);
                gfx->drawRect(12, y - 2, 216, 36, 0xFFFF);
                gfx->setTextColor(0x0000);
            } else {
                gfx->fillRect(14, y, 212, 32, 0x1082);
                gfx->drawRect(14, y, 212, 32, 0x4208);
                gfx->setTextColor(0xBDF7);
            }

            gfx->setTextSize(2);
            gfx->setCursor(20, y + 8);
            if (isSel) gfx->print("> ");
            else       gfx->print("  ");

            gfx->setTextSize(1);
            gfx->setCursor(44, y + 12);
            gfx->print(items[i]);
        }

        gfx->setTextSize(1);
        gfx->setTextColor(0x7BEF);
        gfx->setCursor(18, 220);
        gfx->print("Op/Ned: Vaelg   A/Start: OK");
    };

    drawSetupMenu(menuSel);
    uint32_t lastInput = millis();
    static uint32_t bootSetupStart = 0;
    static bool bootSetupDown = false;

    while (true) {
        uint32_t pad = controller_read_input();
        bool up    = !(pad & (1 << 0));
        bool down  = !(pad & (1 << 1));
        bool start = !(pad & (1 << 5));
        bool a     = !(pad & (1 << 6));
        bool b     = !(pad & (1 << 7));

        // BOOT-knap navigation i setup menuen
        if (digitalRead(0) == LOW) {
            if (!bootSetupDown) {
                bootSetupDown = true;
                bootSetupStart = millis();
            }
        } else {
            if (bootSetupDown) {
                uint32_t dur = millis() - bootSetupStart;
                bootSetupDown = false;
                if (dur > 600) {
                    a = true; // Langt tryk = Vælg
                } else if (dur > 30) {
                    menuSel = (menuSel + 1) % 3; // Kort tryk = Næste punkt
                    drawSetupMenu(menuSel);
                    lastInput = millis();
                }
            }
        }

        uint32_t now = millis();
        if (now - lastInput > 200) {
            if (up && menuSel > 0) {
                menuSel--;
                drawSetupMenu(menuSel);
                lastInput = now;
            } else if (down && menuSel < 2) {
                menuSel++;
                drawSetupMenu(menuSel);
                lastInput = now;
            } else if (b) {
                return;
            } else if (a || start) {
                lastInput = now;
                if (menuSel == 0) {
                    runControllerSetupWizard();
                    drawSetupMenu(menuSel);
                } else if (menuSel == 1) {
                    controller_reset_mapping();
                    gfx->fillRect(20, 100, 200, 50, 0x0000);
                    gfx->drawRect(20, 100, 200, 50, 0x07E0);
                    gfx->setTextSize(1);
                    gfx->setTextColor(0x07E0);
                    gfx->setCursor(34, 120);
                    gfx->print("Nulstillet til standard!");
                    delay(1200);
                    drawSetupMenu(menuSel);
                } else if (menuSel == 2) {
                    return;
                }
            }
        }
        delay(15);
    }
}

/**
 * runMainMenuLoop()
 * Hovedløkken for startskærmen. Skifter mellem SPIL, VIDEOER, INDSTIL CONTROLLER og USB-TILSTAND.
 */
static String runMainMenuLoop()
{
    int mainSel = 0;
    Serial.println("[MENU] Starter Dashboard menu...");
    digitalWrite(9, HIGH); // Sikr at SD-kort ikke forstyrrer skærmen
    drawDashboard(mainSel);
    Serial.println("[MENU] Dashboard tegnet paa skærmen.");
    uint32_t lastInputTime = millis();
    static uint32_t bootPressStart = 0;
    static bool bootWasDown = false;

    while (true) {
        uint32_t pad = controller_read_input();
        bool up    = !(pad & (1 << 0));
        bool down  = !(pad & (1 << 1));
        bool start = !(pad & (1 << 5));
        bool a     = !(pad & (1 << 6));

        // Hardware BOOT-knap (GPIO 0) understøttelse hvis controlleren driller:
        // Kort tryk (< 0.5s): Skifter til næste menupunkt
        // Langt tryk (> 0.6s): Vælger det markerede punkt (OK)
        if (digitalRead(0) == LOW) {
            if (!bootWasDown) {
                bootWasDown = true;
                bootPressStart = millis();
            }
        } else {
            if (bootWasDown) {
                uint32_t pressDur = millis() - bootPressStart;
                bootWasDown = false;
                if (pressDur > 600) {
                    a = true; // Langt tryk = OK
                } else if (pressDur > 30) {
                    // Kort tryk = Næste punkt
                    mainSel = (mainSel + 1) % 4;
                    drawDashboard(mainSel);
                    lastInputTime = millis();
                }
            }
        }

        uint32_t now = millis();
        if (now - lastInputTime > 200) {
            if (up && mainSel > 0) {
                mainSel--;
                drawDashboard(mainSel);
                lastInputTime = now;
            }
            else if (down && mainSel < 3) {
                mainSel++;
                drawDashboard(mainSel);
                lastInputTime = now;
            }
            else if (a || start) {
                lastInputTime = now;
                if (mainSel == 0) {
                    // Punkt 1: SPIL (NES)
                    String romPath = showSubMenu(true);
                    if (romPath.length() > 0) {
                        gfx->fillScreen(0x0000);
                        gfx->setTextSize(2);
                        gfx->setTextColor(0x07E0);
                        gfx->setCursor(20, 100);
                        gfx->print("Starter spil...");
                        delay(300);
                        return romPath;
                    }
                    drawDashboard(mainSel);
                    delay(200);
                }
                else if (mainSel == 1) {
                    // Punkt 2: VIDEOER
                    while (true) {
                        String vidPath = showSubMenu(false);
                        if (vidPath.length() == 0) break; // B trykket -> tilbage til Dashboard
                        playVideoFile(vidPath);
                    }
                    drawDashboard(mainSel);
                    delay(200);
                }
                else if (mainSel == 2) {
                    // Punkt 3: INDSTIL CONTROLLER
                    runControllerSetupMenu();
                    drawDashboard(mainSel);
                    delay(200);
                }
                else if (mainSel == 3) {
                    // Punkt 4: USB OVERFØRSEL
                    triggerUsbMscRestart();
                }
            }
        }
        delay(15);
    }
}

// ====================================================================
// 5. ARDUINO SETUP & HOVEDPROGRAM
// ====================================================================
void setup()
{
    Serial.begin(115200);
    delay(500);
    Serial.println("\n==================================");
    Serial.println("   ESP32-S3 RETRO KONSOL START    ");
    Serial.println("==================================");

    // Initialiser Chip-Select pins til skærm og SD-kort, samt BOOT-knap
    pinMode(10, OUTPUT); // Skærm CS
    pinMode(9, OUTPUT);  // SD-kort CS
    pinMode(0, INPUT_PULLUP); // Fysisk BOOT-knap til backup-navigation
    digitalWrite(10, HIGH); // Deaktiver skærm
    digitalWrite(9, HIGH);  // Deaktiver SD-kort
    pinMode(13, INPUT_PULLUP); // VIGTIGT: SD-standarden kræver pull-up på MISO for at undgå flydende bus/støj

    // Tjek om vi skal boote direkte i USB Storage Mode
    prefs.begin("nes_cfg", false);
    bool isMscMode = prefs.getBool("msc_mode", false);
    prefs.end();

    // 1. Initialiser skærmen FØRST (så den får ren kontrol over SPI-bussen)
    display_begin();

    delay(150); // Giv SD-kortets interne controller tid til at vågne efter strømtilslutning

    // 2. Start og mount SD-kortet på den delte SPI-bus
    bool sdMounted = false;
    for (int retry = 1; retry <= 5; retry++) {
        digitalWrite(10, HIGH);
        digitalWrite(9, HIGH);
        SD.end();
        delay(60);

        SPI.begin(12, 13, 11, 9);
        uint32_t sdFreq = (retry <= 2) ? 16000000 : ((retry <= 4) ? 8000000 : 4000000);
        if (SD.begin(9, SPI, sdFreq, FSROOT)) {
            File root = SD.open("/");
            if (root) {
                root.close();
                sdMounted = true;
                Serial.printf("[SD] SD-kort mountet succesfuldt ved %u MHz (forsoeg %d)!\n", sdFreq / 1000000, retry);
                break;
            }
        }
        Serial.printf("[SD] Forsoeg %d fejlede, proever igen...\n", retry);
        delay(120);
    }
    digitalWrite(9, HIGH); // Sikr at SD-kortet deaktiveres efter mount

    if (!sdMounted) {
        Serial.println("FEJL: SD-kort mount fejlede efter 5 forsoeg! Tjek ledninger og 3.3V/5V stroem.");
        if (gfx) {
            gfx->fillScreen(0x0000);
            gfx->setTextSize(1);
            gfx->setTextColor(0xF800);
            gfx->setCursor(10, 80);
            gfx->println("SD mount fejl!");
            gfx->setTextColor(0xFFFF);
            gfx->setCursor(10, 100);
            gfx->println("Tjek ledninger / SD-kort.");
        }
        while (1) delay(1000);
    }

    // Sørg for at standardmapperne findes på kortet
    if (!SD.exists("/roms")) SD.mkdir("/roms");
    if (!SD.exists("/covers")) SD.mkdir("/covers");
    if (!SD.exists("/videos")) SD.mkdir("/videos");
    digitalWrite(9, HIGH); // Sikr at SD deaktiveres inden vi går til menuen

    // Hvis vi er i USB Storage mode, kør det med det samme og stop videre opstart
    if (isMscMode) {
        runUsbMscMode();
        return;
    }

    // Initialiser controllers (USB Host og Bluetooth LE scanner)
    controller_init();

    // Vis startskærmen og lad brugeren vælge spil eller video
    String chosenRom = runMainMenuLoop();
    static char fullFilename[256];
    strncpy(fullFilename, chosenRom.c_str(), sizeof(fullFilename));

    char *argv[1];
    argv[0] = fullFilename;

    // Start Nofrendo NES-emulatoren med det valgte spil
    Serial.printf("Starter NES ROM: %s\n", fullFilename);
    Serial.printf("[MEM] Ledig intern RAM: %u bytes, Ledig PSRAM: %u bytes\n",
                  heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    nofrendo_main(1, argv);
}

void loop()
{
    // Nofrendo og afspillere styrer deres egne løkker, så loop() er tom
    delay(1000);
}
