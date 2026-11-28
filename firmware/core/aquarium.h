#ifndef HOLO_AQUARIUM_H
#define HOLO_AQUARIUM_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum { HQ_WIDTH = 320, HQ_HEIGHT = 240, HQ_ROWS = 24, HQ_FISH = 10, HQ_SPECIES = 28, HQ_CARD_BYTES = (6 * HQ_SPECIES + 7) / 8, HQ_EVENTS = 48, HQ_POINTERS = 12, HQ_IDENTITY_BYTES = 180, HQ_CARE_BYTES = 130, HQ_LAYOUT_BYTES = 8, HQ_SAVE_BYTES = 1417 };
enum { HQ_LOCAL_BYTES=40, HQ_ZONE_BYTES=50, HQ_VISITOR_BYTES=12 };
enum { HQ_TANK_RESIDENTS = 5, HQ_TANK_VISITORS = 3, HQ_TANK_FISH = 8,
       HQ_TANK_STORE = 400, HQ_TANK_PRESETS = 4, HQ_TANK_DECORS = 15, HQ_TANK_POSITIONS = 3 };
enum { HQ_IDLE, HQ_FORAGE, HQ_SCARED, HQ_INTERACT, HQ_SLEEP, HQ_DEPARTING };
enum { HQ_FEED = 1, HQ_EVOLVE, HQ_PULSE, HQ_RECORD };
enum { HQ_TECH_COUNT = 12, HQ_SHOP_ITEMS = 8, HQ_FEEDER_ITEM = 6, HQ_FILTER_ITEM = 7, HQ_SHOP_BUY = 0, HQ_SHOP_ON = 1, HQ_SHOP_OFF = 2 };
enum { HQ_DISABLE_TILT = 1, HQ_DISABLE_NOISE = 2, HQ_SENSOR_MASK = 3 };
enum { HQ_MARKET_PASS, HQ_MARKET_PROP, HQ_MARKET_FOOD };
enum { HQ_FOODS = 4, HQ_PROPS = 3, HQ_MARKET_BYTES = 8 };
typedef struct HqEngine HqEngine;
typedef struct HqSettings {
    uint16_t night_start, night_end;
    uint8_t night_enabled, auto_sleep, volume, form;
} HqSettings;
typedef struct HqFishStatus { uint8_t species, rarity, sync, form, state, entering; } HqFishStatus;
typedef struct HqEvent { uint32_t time; uint8_t species, region, kind, form; } HqEvent;
typedef struct HqStatus {
    uint32_t samples, tech;
    uint32_t discovery;
    uint8_t region, count, sleep, night, beacons[2];
    HqFishStatus fish[HQ_FISH];
    uint8_t sync[HQ_SPECIES];
    HqSettings settings;
    uint8_t event_count, reserved, sensor_support, sensor_disabled;
} HqStatus;
void hq_visitor_status(const HqEngine *,uint8_t out[HQ_VISITOR_BYTES]);
void hq_zone_status(const HqEngine *,uint8_t out[HQ_ZONE_BYTES]);
void hq_local_status(const HqEngine *,uint8_t out[HQ_LOCAL_BYTES]);
size_t hq_engine_bytes(void);
size_t hq_engine_alignment(void);
HqEngine *hq_init(void *storage, size_t bytes, uint32_t seed);
void hq_tick(HqEngine *, uint32_t now);
// HoloCubic optical output; render and compensate one RGB565 stripe before DMA.
void hq_render_prism(const HqEngine *, uint16_t *buffer, int top, int rows);
void hq_render(const HqEngine *, uint16_t *buffer, int top, int rows);
// preview: 0 follows the device; 1, 2 and 3 select glyph, outline and hologram.
void hq_render_preview(const HqEngine *, uint16_t *buffer, int top, int rows, unsigned preview);
void hq_status(const HqEngine *, HqStatus *);
int hq_event(const HqEngine *, unsigned index, HqEvent *);
void hq_layout_status(const HqEngine *,unsigned zone,uint8_t out[HQ_LAYOUT_BYTES]);
int hq_configure_layout(HqEngine *,unsigned zone,unsigned object,unsigned station,unsigned strength);
int hq_equip_in_zone(HqEngine *,unsigned zone,unsigned category,unsigned item,unsigned action);
int hq_shop(HqEngine *, unsigned item, unsigned action);
int hq_trade(HqEngine *, unsigned category, unsigned item, unsigned action);
void hq_market_status(const HqEngine *, uint8_t out[HQ_MARKET_BYTES]);
int hq_region_available(const HqEngine *, unsigned region);
int hq_food_available(const HqEngine *, unsigned food);
// owned, active, regional invitation flags, light, current, vegetation
// Typical (identity 0) or individual comfort: low/high degrees Celsius, light level.
int hq_fish_preferences(unsigned species, uint32_t identity, int out[3]);
int hq_water_temperature(const HqEngine *);
void hq_habitat_status(const HqEngine *, uint8_t out[6]);
void hq_care_status(const HqEngine *, uint8_t out[HQ_CARE_BYTES]);
void hq_collection_status(const HqEngine *, uint32_t *shiny, uint8_t cards[HQ_CARD_BYTES]);
void hq_identity_status(const HqEngine *, uint8_t out[HQ_IDENTITY_BYTES]);
int hq_pointer(HqEngine *, unsigned action, uint32_t id);
int hq_invite(HqEngine *);
int hq_invite_request(HqEngine *, uint32_t token);
unsigned hq_invite_region(const HqEngine *);
unsigned hq_invite_stage(const HqEngine *);
unsigned hq_capacity(const HqEngine *);
int hq_calibrate(HqEngine *);
void hq_region(HqEngine *, unsigned region);
int hq_feed(HqEngine *, int x, unsigned count);
void hq_motion_3d(HqEngine *,float ax,float ay,float az);
void hq_motion(HqEngine *, float ax, float ay);
void hq_noise(HqEngine *, uint16_t amplitude);
void hq_noise_impulse(HqEngine *, uint16_t amplitude, uint16_t transient);
void hq_set_clock(HqEngine *, uint32_t epoch, int minutes);
int hq_set_sensor_disabled(HqEngine *, unsigned mask);
void hq_set_settings(HqEngine *, const HqSettings *);
int hq_upgrade(HqEngine *, unsigned node);
int hq_beacon(HqEngine *, unsigned slot, unsigned id);
int hq_shell(HqEngine *, const char *text, unsigned bytes);
uint32_t hq_sound(const HqEngine *);
size_t hq_save(const HqEngine *, void *data, size_t capacity);
int hq_restore(HqEngine *, const void *data, size_t bytes);
int hq_save_due(const HqEngine *);
void hq_saved(HqEngine *);
#ifdef __cplusplus
}
#endif
#endif
