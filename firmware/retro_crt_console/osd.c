/* start rewrite from: https://github.com/espressif/esp32-nesemu.git */
#include <stdio.h>
#include <string.h>

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <freertos/task.h>
#include <freertos/queue.h>

#include <esp_heap_caps.h>
#include <esp_system.h>

#include <noftypes.h>

#include <event.h>
#include <gui.h>
#include <log.h>
#include <nes/nes.h>
#include <nes/nes_pal.h>
#include <nes/nesinput.h>
#include <nes/nesstate.h>
#include <nofconfig.h>
#include <osd.h>

#include "hw_config.h"

TimerHandle_t timer;

/* memory allocation */
extern void *mem_alloc(int size, bool prefer_fast_memory)
{
	void *ptr = NULL;
	if (prefer_fast_memory)
	{
		ptr = heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
		if (!ptr)
		{
			ptr = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
		}
	}
	else
	{
		ptr = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
		if (!ptr)
		{
			ptr = heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
		}
	}
	return ptr;
}

/* sound */
extern int osd_init_sound();
extern void osd_stopsound();
extern void do_audio_frame();
extern void osd_getsoundinfo(sndinfo_t *info);
extern void sound_volume_up();
extern void sound_volume_down();
extern int sound_get_volume();
extern void sound_clear_dma();

/* display */
extern void display_init();
extern void display_write_frame(const uint8_t *data[]);
extern void display_clear();
extern void display_draw_pause_menu(int sel, int slot, bool slot_exists, int volume_pct, const char *status_msg);

//This runs on core 0.
QueueHandle_t vidQueue;
static volatile bool s_sd_busy = false;
static volatile bool s_display_busy = false;

static void displayTask(void *arg)
{
	bitmap_t *bmp = NULL;
	while (1)
	{
		if (xQueueReceive(vidQueue, &bmp, portMAX_DELAY) == pdTRUE && bmp != NULL)
		{
			if (!s_sd_busy)
			{
				s_display_busy = true;
				display_write_frame((const uint8_t **)bmp->line);
				s_display_busy = false;
			}
		}
		// VIGTIGT: 1ms yield sikrer, at FreeRTOS IDLE-tasken på Core 0 får tid til at køre
		vTaskDelay(pdMS_TO_TICKS(1));
	}
}

/* get info */
static char fb[1]; //dummy
bitmap_t *myBitmap;

/* initialise video */
static int init(int width, int height)
{
	return 0;
}

static void shutdown(void)
{
}

/* set a video mode */
static int set_mode(int width, int height)
{
	return 0;
}

/* copy nes palette over to hardware */
uint16 myPalette[256];
static void set_palette(rgb_t *pal)
{
	uint16 c;

	int i;

	for (i = 0; i < 256; i++)
	{
		c = (pal[i].b >> 3) + ((pal[i].g >> 2) << 5) + ((pal[i].r >> 3) << 11);
		//myPalette[i]=(c>>8)|((c&0xff)<<8);
		myPalette[i] = c;
	}
}

/* clear all frames to a particular color */
static void clear(uint8 color)
{
	// SDL_FillRect(mySurface, 0, color);
	display_clear();
}

/* acquire the directbuffer for writing */
static bitmap_t *lock_write(void)
{
	// SDL_LockSurface(mySurface);
	myBitmap = bmp_createhw((uint8 *)fb, NES_SCREEN_WIDTH, NES_SCREEN_HEIGHT, NES_SCREEN_WIDTH * 2);
	return myBitmap;
}

/* release the resource */
static void free_write(int num_dirties, rect_t *dirty_rects)
{
	bmp_destroy(&myBitmap);
}

static void custom_blit(bitmap_t *bmp, int num_dirties, rect_t *dirty_rects)
{
	if (!s_sd_busy)
	{
		xQueueSend(vidQueue, &bmp, 0);
	}
	do_audio_frame();
}

viddriver_t sdlDriver =
	{
		"Simple DirectMedia Layer", /* name */
		init,						/* init */
		shutdown,					/* shutdown */
		set_mode,					/* set_mode */
		set_palette,				/* set_palette */
		clear,						/* clear */
		lock_write,					/* lock_write */
		free_write,					/* free_write */
		custom_blit,				/* custom_blit */
		false						/* invalidate flag */
};

void osd_getvideoinfo(vidinfo_t *info)
{
	info->default_width = NES_SCREEN_WIDTH;
	info->default_height = NES_SCREEN_HEIGHT;
	info->driver = &sdlDriver;
}

/* input */
extern void controller_init();
extern uint32_t controller_read_input();

static void osd_initinput()
{
	controller_init();
}

static void osd_freeinput(void)
{
}

// Gemmer spillets batteri-SRAM (.sav) til SD-kortet (både automatisk ved ændring og før exit)
static void osd_sync_sram(bool force_now)
{
	static bool s_initialized = false;
	static uint32_t s_last_saved_hash = 0;
	static uint32_t s_last_seen_hash = 0;
	static int s_frame_div = 0;
	static int s_dirty_ticks = 0;

	if (!force_now)
	{
		s_frame_div++;
		if (s_frame_div < 30) // Tjek kun hver 30. frame (0,5 sekund) for ikke at belaste CPU
			return;
		s_frame_div = 0;
	}

	nes_t *nes = nes_getcontextptr();
	if (!nes || !nes->rominfo)
		return;

	rominfo_t *rominfo = nes->rominfo;
	if (!(rominfo->flags & ROM_FLAG_BATTERY) || !rominfo->sram || rominfo->sram_banks <= 0)
		return;

	int sram_len = 0x0400 * rominfo->sram_banks;
	uint32_t hash = 2166136261u;
	for (int i = 0; i < sram_len; i++)
	{
		hash ^= rominfo->sram[i];
		hash *= 16777619u;
	}

	if (!s_initialized)
	{
		s_last_saved_hash = hash;
		s_last_seen_hash = hash;
		s_initialized = true;
		return;
	}

	if (hash != s_last_seen_hash)
	{
		s_last_seen_hash = hash;
		s_dirty_ticks = 3; // Vent 1,5 sekund efter sidste SRAM-skrivning før vi gemmer til SD
	}
	else if (s_dirty_ticks > 0)
	{
		s_dirty_ticks--;
	}

	bool should_write = (force_now && (hash != s_last_saved_hash)) ||
						(!force_now && s_dirty_ticks == 0 && (hash != s_last_saved_hash));

	if (should_write)
	{
		char fn[PATH_MAX + 1];
		strncpy(fn, rominfo->filename, PATH_MAX);
		fn[PATH_MAX] = '\0';
		osd_newextension(fn, ".sav");

		// Pausér skærmopdatering på Core 0 mens vi skriver til SD-kortet på den delte SPI-bus
		s_sd_busy = true;
		for (int wait_i = 0; wait_i < 10 && s_display_busy; wait_i++)
		{
			vTaskDelay(pdMS_TO_TICKS(10));
		}

		FILE *fp = fopen(fn, "wb");
		if (fp != NULL)
		{
			fwrite(rominfo->sram, 0x0400, rominfo->sram_banks, fp);
			fflush(fp);
			fclose(fp);
			s_last_saved_hash = hash;
			s_dirty_ticks = 0;
			printf("[SAVE] Batteri-SRAM gemt til SD-kort: %s\n", fn);
		}
		else
		{
			printf("[SAVE] FEJL: Kunne ikke skrive .sav fil: %s\n", fn);
		}

		s_sd_busy = false;
	}
}

static bool osd_state_slot_exists(int slot)
{
	nes_t *nes = nes_getcontextptr();
	if (!nes || !nes->rominfo || !nes->rominfo->filename[0])
		return false;

	char fn[PATH_MAX + 1];
	char ext[5];
	memset(fn, 0, sizeof(fn));
	strncpy(fn, nes->rominfo->filename, PATH_MAX - 4);
	snprintf(ext, sizeof(ext), ".ss%d", slot);
	osd_newextension(fn, ext);

	FILE *fp = fopen(fn, "rb");
	if (!fp)
		return false;
	fseek(fp, 0, SEEK_END);
	long sz = ftell(fp);
	fclose(fp);
	return (sz > 16);
}

static void osd_run_pause_menu(void)
{
	static int s_current_slot = 0;
	int sel = 0;
	char status_msg[40] = "";

	// Pausér Core 0 displayTask og ryd lydbuffer så SPI og højtaler er helt stille i pausen
	s_sd_busy = true;
	for (int w = 0; w < 20 && s_display_busy; w++)
	{
		vTaskDelay(pdMS_TO_TICKS(10));
	}
	sound_clear_dma();

	// Vent til Select + Start slippes før menu-navigation starter
	while (((controller_read_input() & ((1 << 4) | (1 << 5))) != ((1 << 4) | (1 << 5))))
	{
		vTaskDelay(pdMS_TO_TICKS(15));
	}

	bool slot_exists = osd_state_slot_exists(s_current_slot);
	display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);

	TickType_t last_input = xTaskGetTickCount();
	while (1)
	{
		uint32_t pad = controller_read_input();
		bool up    = ((pad & (1 << 0)) == 0);
		bool down  = ((pad & (1 << 1)) == 0);
		bool left  = ((pad & (1 << 2)) == 0);
		bool right = ((pad & (1 << 3)) == 0);
		bool start = ((pad & (1 << 5)) == 0);
		bool a     = ((pad & (1 << 6)) == 0);
		bool b     = ((pad & (1 << 7)) == 0);

		TickType_t now = xTaskGetTickCount();
		if ((now - last_input) > pdMS_TO_TICKS(180))
		{
			if (b)
			{
				break;
			}
			else if (up)
			{
				sel = (sel + 5) % 6;
				status_msg[0] = '\0';
				display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
				last_input = now;
			}
			else if (down)
			{
				sel = (sel + 1) % 6;
				status_msg[0] = '\0';
				display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
				last_input = now;
			}
			else if (left || right)
			{
				if (sel == 1)
				{
					s_current_slot = right ? ((s_current_slot + 1) % 5) : ((s_current_slot + 4) % 5);
					state_setslot(s_current_slot);
					slot_exists = osd_state_slot_exists(s_current_slot);
					status_msg[0] = '\0';
					display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
					last_input = now;
				}
				else if (sel == 4)
				{
					if (right) sound_volume_up();
					else       sound_volume_down();
					status_msg[0] = '\0';
					display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
					last_input = now;
				}
			}
			else if (a || start)
			{
				if (sel == 0)
				{
					break; // Fortsæt spil
				}
				else if (sel == 1)
				{
					s_current_slot = (s_current_slot + 1) % 5;
					state_setslot(s_current_slot);
					slot_exists = osd_state_slot_exists(s_current_slot);
					status_msg[0] = '\0';
					display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
					last_input = now;
				}
				else if (sel == 2)
				{
					state_setslot(s_current_slot);
					snprintf(status_msg, sizeof(status_msg), "Gemmer i Slot %d...", s_current_slot);
					display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
					if (state_save() == 0)
					{
						slot_exists = true;
						snprintf(status_msg, sizeof(status_msg), "Gemt i Slot %d!", s_current_slot);
					}
					else
					{
						snprintf(status_msg, sizeof(status_msg), "Fejl ved gemning!");
					}
					display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
					last_input = now;
				}
				else if (sel == 3)
				{
					if (slot_exists)
					{
						state_setslot(s_current_slot);
						if (state_load() == 0)
						{
							printf("[STATE] Indlaeste Slot %d!\n", s_current_slot);
							break; // Genoptag direkte i det indlæste state!
						}
						snprintf(status_msg, sizeof(status_msg), "Fejl ved indlaesning!");
					}
					else
					{
						snprintf(status_msg, sizeof(status_msg), "Slot %d er tomt!", s_current_slot);
					}
					display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
					last_input = now;
				}
				else if (sel == 4)
				{
					sound_volume_up();
					display_draw_pause_menu(sel, s_current_slot, slot_exists, sound_get_volume() * 10, status_msg);
					last_input = now;
				}
				else if (sel == 5)
				{
					osd_sync_sram(true);
					esp_restart();
				}
			}
		}
		vTaskDelay(pdMS_TO_TICKS(15));
	}

	// Vent til A/B/Start/Select slippes så spillet ikke modtager menuklikket
	while ((controller_read_input() & 0xF0) != 0xF0)
	{
		vTaskDelay(pdMS_TO_TICKS(15));
	}

	s_sd_busy = false;
}

void osd_getinput(void)
{
	const int ev[32] = {
		event_joypad1_up, event_joypad1_down, event_joypad1_left, event_joypad1_right,
		event_joypad1_select, event_joypad1_start, event_joypad1_a, event_joypad1_b,
		event_state_save, event_state_load, 0, 0,
		0, 0, 0, 0,
		0, 0, 0, 0,
		0, 0, 0, 0,
		0, 0, 0, 0,
		0, 0, 0, 0};
	static int oldb = 0xffff;
	uint32_t b = controller_read_input();

	// Select (bit 4) + Start (bit 5) -> Åbn Save State / Spil-menu
	bool btnSelect = ((b & (1 << 4)) == 0);
	bool btnStart  = ((b & (1 << 5)) == 0);
	if (btnSelect && btnStart)
	{
		osd_run_pause_menu();
		b = controller_read_input();
		btnSelect = ((b & (1 << 4)) == 0);
		btnStart  = ((b & (1 << 5)) == 0);
	}

	// Start (bit 5) + A (bit 6) samtidig -> afslut spil og gå til hovedmenuen
	// (Ignoreres hvis X eller Y holdes nede, så Start+Y ikke genstarter konsollen!)
	bool btnA     = ((b & (1 << 6)) == 0);
	bool btnX     = ((b & (1 << 10)) == 0);
	bool btnY     = ((b & (1 << 11)) == 0);
	bool btnUp    = ((b & (1 << 0)) == 0);
	bool btnDown  = ((b & (1 << 1)) == 0);

	// Volumenkontrol: Start + X (eller Start + Op) = Op, Start + Y (eller Start + Ned) = Ned
	static int vol_cooldown = 0;
	if (vol_cooldown > 0) vol_cooldown--;
	if (btnStart && !btnSelect && (btnX || btnUp) && vol_cooldown == 0)
	{
		sound_volume_up();
		vol_cooldown = 10; // ~160 ms mellem trin ved 60 Hz
	}
	else if (btnStart && !btnSelect && (btnY || btnDown) && vol_cooldown == 0)
	{
		sound_volume_down();
		vol_cooldown = 10;
	}

	// Tjek om spillet har gemt i batteri-SRAM (f.eks. Zelda save) og synkronisér til SD-kort
	osd_sync_sram(false);

	static int exit_combo_count = 0;
	if (btnStart && !btnSelect && btnA && !btnX && !btnY)
	{
		exit_combo_count++;
		if (exit_combo_count >= 12) // ca. 0.2 sekund
		{
			osd_sync_sram(true); // Gem eventuel ugemt SRAM før genstart!
			esp_restart();
		}
	}
	else
	{
		exit_combo_count = 0;
	}

	uint32_t chg = b ^ oldb;
	int x;
	oldb = b;
	event_t evh;
	// nofrendo_log_printf("Input: %x\n", b);
	for (x = 0; x < 16; x++)
	{
		if (chg & 1)
		{
			evh = event_get(ev[x]);
			if (evh)
				evh((b & 1) ? INP_STATE_BREAK : INP_STATE_MAKE);
		}
		chg >>= 1;
		b >>= 1;
	}
}

void osd_getmouse(int *x, int *y, int *button)
{
}

/* init / shutdown */
static int logprint(const char *string)
{
	return printf("%s", string);
}

int osd_init()
{
	nofrendo_log_chain_logfunc(logprint);

	if (osd_init_sound())
		return -1;

	display_init();
	vidQueue = xQueueCreate(1, sizeof(bitmap_t *));
	
	// displayTask skal køre med prioritet 0 (samme som IDLE) så den deler CPU 0 harmonisk
	xTaskCreatePinnedToCore(&displayTask, "displayTask", 4096, NULL, 0, NULL, 0);
	osd_initinput();
	return 0;
}

void osd_shutdown()
{
	osd_stopsound();
	osd_freeinput();
}

char configfilename[] = "na";
int osd_main(int argc, char *argv[])
{
	config.filename = configfilename;

	return main_loop(argv[0], system_autodetect);
}

//Seemingly, this will be called only once. Should call func with a freq of frequency,
int osd_installtimer(int frequency, void *func, int funcsize, void *counter, int countersize)
{
	nofrendo_log_printf("Timer install, configTICK_RATE_HZ=%d, freq=%d\n", configTICK_RATE_HZ, frequency);
	timer = xTimerCreate("nes", configTICK_RATE_HZ / frequency, pdTRUE, NULL, func);
	xTimerStart(timer, 0);
	return 0;
}

/* filename manipulation */
void osd_fullname(char *fullname, const char *shortname)
{
	strncpy(fullname, shortname, PATH_MAX);
}

/* This gives filenames for storage of saves */
char *osd_newextension(char *string, char *ext)
{
	// dirty: assume both extensions is 3 characters
	size_t l = strlen(string);
	string[l - 3] = ext[1];
	string[l - 2] = ext[2];
	string[l - 1] = ext[3];

	return string;
}

/* This gives filenames for storage of PCX snapshots */
int osd_makesnapname(char *filename, int len)
{
	return -1;
}
