#include "info.h"
#include <pebble.h>

// Margins kept clear at the edge of the usable area.
#define RECT_EDGE_MARGIN 4
#define ROUND_EDGE_MARGIN 4

static Window *s_window;
static TextLayer *s_textlayer_date;
static TextLayer *s_textlayer_time;
static TextLayer *s_textlayer_battery;
static TextLayer *s_textlayer_bluetooth;
static TextLayer *s_textlayer_ampm;

static GFont s_font_time;    // loaded from a resource, must be unloaded
static GFont s_font_date;
static GFont s_font_status;

// The bands the rows are laid out in, kept so the date row can be re-fitted
// when the date string changes length.
static GRect s_date_band;

static char s_time_buffer[8] = "";
static char s_ampm_buffer[4] = "";
static char s_date_buffer[32] = "";
static char s_battery_buffer[8] = "";

// Time font ladder, largest first. Each platform declares its own pixel sizes
// for these six names in package.json, so the rungs are already scaled to the
// screen; this picks the largest one that actually fits. The rungs are spaced
// a few pixels apart near the top so that whichever one the fit test lands on
// is close to the largest the display could possibly show.
static const uint32_t TIME_FONT_LADDER[] = {
  RESOURCE_ID_FONT_TIME_XXL,
  RESOURCE_ID_FONT_TIME_XL,
  RESOURCE_ID_FONT_TIME_L,
  RESOURCE_ID_FONT_TIME_M,
  RESOURCE_ID_FONT_TIME_S,
  RESOURCE_ID_FONT_TIME_XS,
};

// Date and status stay on system fonts: they render localised month/day names,
// which a subset font resource could not cover.
static const char * const SYSTEM_FONT_LADDER[] = {
  FONT_KEY_GOTHIC_28_BOLD,
  FONT_KEY_GOTHIC_24_BOLD,
  FONT_KEY_GOTHIC_18_BOLD,
  FONT_KEY_GOTHIC_14_BOLD,
};

static GSize measure_text(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(
      text, font, GRect(0, 0, 1000, 1000),
      GTextOverflowModeWordWrap, GTextAlignmentLeft);
}

#ifdef PBL_ROUND
static int32_t isqrt(int32_t value) {
  if (value <= 0) return 0;
  int32_t x = value;
  int32_t y = (x + 1) / 2;
  while (y < x) {
    x = y;
    y = (x + value / x) / 2;
  }
  return x;
}
#endif

// Widest span of screen available across the vertical band [y0, y1). On a round
// display the limit is the chord at whichever edge of the band sits furthest
// from the centre, so text is fitted to the circle rather than to a bounding
// box that the bezel cuts into.
static int16_t band_width(GRect bounds, int16_t y0, int16_t y1) {
#ifdef PBL_ROUND
  int32_t radius = bounds.size.w / 2;
  int32_t center_y = bounds.origin.y + bounds.size.h / 2;
  int32_t d0 = abs(y0 - center_y);
  int32_t d1 = abs(y1 - center_y);
  int32_t dy = d0 > d1 ? d0 : d1;
  if (dy >= radius) return 0;
  int32_t width = 2 * isqrt(radius * radius - dy * dy) - 2 * ROUND_EDGE_MARGIN;
  return width > 0 ? (int16_t)width : 0;
#else
  return bounds.size.w - 2 * RECT_EDGE_MARGIN;
#endif
}

// Largest font in the ladder whose rendering of sample fits max_w by max_h,
// falling back to the smallest rung if nothing fits.
static GFont pick_system_font(const char *sample, int16_t max_w, int16_t max_h) {
  for (uint32_t i = 0; i < ARRAY_LENGTH(SYSTEM_FONT_LADDER); i++) {
    GFont font = fonts_get_system_font(SYSTEM_FONT_LADDER[i]);
    GSize size = measure_text(sample, font);
    if (size.w <= max_w && size.h <= max_h) return font;
  }
  return fonts_get_system_font(SYSTEM_FONT_LADDER[ARRAY_LENGTH(SYSTEM_FONT_LADDER) - 1]);
}

static GFont pick_time_font(const char *sample, int16_t max_w, int16_t max_h) {
  for (uint32_t i = 0; i < ARRAY_LENGTH(TIME_FONT_LADDER); i++) {
    GFont font = fonts_load_custom_font(resource_get_handle(TIME_FONT_LADDER[i]));
    if (!font) continue;
    GSize size = measure_text(sample, font);
    if (size.w <= max_w && size.h <= max_h) return font;
    fonts_unload_custom_font(font);
  }
  return fonts_load_custom_font(
      resource_get_handle(TIME_FONT_LADDER[ARRAY_LENGTH(TIME_FONT_LADDER) - 1]));
}

// Centre a single line of text vertically inside its band.
static void fit_layer_to_band(TextLayer *layer, GRect band, const char *text, GFont font) {
  GSize size = measure_text(text, font);
  int16_t y = band.origin.y + (band.size.h - size.h) / 2;
  layer_set_frame(text_layer_get_layer(layer), GRect(band.origin.x, y, band.size.w, size.h + 4));
}

// Date length varies with locale and weekday, so refit whenever it changes.
static void apply_date_font(void) {
  s_font_date = pick_system_font(s_date_buffer, s_date_band.size.w, s_date_band.size.h);
  text_layer_set_font(s_textlayer_date, s_font_date);
  fit_layer_to_band(s_textlayer_date, s_date_band, s_date_buffer, s_font_date);
}

static TextLayer *make_text_layer(Layer *parent, GRect frame, GTextAlignment alignment) {
  TextLayer *layer = text_layer_create(frame);
  text_layer_set_background_color(layer, GColorClear);
  text_layer_set_text_color(layer, GColorWhite);
  text_layer_set_text_alignment(layer, alignment);
  layer_add_child(parent, text_layer_get_layer(layer));
  return layer;
}

static void initialise_ui(void) {
  s_window = window_create();
  Layer *window_layer = window_get_root_layer(s_window);
  GRect bounds = layer_get_bounds(window_layer);

  window_set_background_color(s_window, PBL_IF_COLOR_ELSE(GColorOxfordBlue, GColorBlack));

  // Three rows - date, time, status - stacked around the centre and sized as a
  // share of the screen rather than in fixed pixels, so the block grows with
  // the display instead of hugging 144x168 proportions.
  int16_t height = bounds.size.h;
  int16_t center_y = bounds.origin.y + height / 2;
  // A round display is only wide near its centre, so the rows are packed more
  // tightly there: pushing the date and status bands out towards the top and
  // bottom would leave them a chord too narrow to hold a readable font.
  int16_t date_h = height * PBL_IF_ROUND_ELSE(15, 16) / 100;
  int16_t time_h = height * PBL_IF_ROUND_ELSE(36, 42) / 100;
  int16_t status_h = height * PBL_IF_ROUND_ELSE(15, 16) / 100;
  int16_t gap = height * PBL_IF_ROUND_ELSE(2, 3) / 100;

  int16_t time_y = center_y - time_h / 2;
  int16_t date_y = time_y - gap - date_h;
  int16_t status_y = time_y + time_h + gap;

  int16_t date_w = band_width(bounds, date_y, date_y + date_h);
  int16_t time_w = band_width(bounds, time_y, time_y + time_h);
  int16_t status_w = band_width(bounds, status_y, status_y + status_h);

  s_date_band = GRect(bounds.origin.x + (bounds.size.w - date_w) / 2, date_y, date_w, date_h);
  GRect time_band = GRect(bounds.origin.x + (bounds.size.w - time_w) / 2, time_y, time_w, time_h);
  GRect status_band = GRect(bounds.origin.x + (bounds.size.w - status_w) / 2, status_y, status_w, status_h);

  // "88:88" is the widest the clock ever gets, in either 12h or 24h mode.
  s_font_time = pick_time_font("88:88", time_band.size.w, time_band.size.h);

  // The status row holds its items side by side, so fit the font to all of them
  // at once. In 24h mode there is no AM/PM to place, which frees up room for a
  // larger font.
  const char *status_sample = clock_is_24h_style() ? "BT OFF 100%" : "BT OFF PM 100%";
  s_font_status = pick_system_font(status_sample, status_band.size.w, status_band.size.h);

  s_textlayer_date = make_text_layer(window_layer, s_date_band, GTextAlignmentCenter);

  s_textlayer_time = make_text_layer(window_layer, time_band, GTextAlignmentCenter);
  text_layer_set_font(s_textlayer_time, s_font_time);
  fit_layer_to_band(s_textlayer_time, time_band, "88:88", s_font_time);

  // The three status items share one band, each spanning it with a different
  // alignment. They cannot collide because the font was chosen to fit all
  // three across the band's width.
  s_textlayer_bluetooth = make_text_layer(window_layer, status_band, GTextAlignmentLeft);
  s_textlayer_ampm = make_text_layer(window_layer, status_band, GTextAlignmentCenter);
  s_textlayer_battery = make_text_layer(window_layer, status_band, GTextAlignmentRight);

  text_layer_set_font(s_textlayer_bluetooth, s_font_status);
  text_layer_set_font(s_textlayer_ampm, s_font_status);
  text_layer_set_font(s_textlayer_battery, s_font_status);
  fit_layer_to_band(s_textlayer_bluetooth, status_band, "BT OFF", s_font_status);
  fit_layer_to_band(s_textlayer_ampm, status_band, "BT OFF", s_font_status);
  fit_layer_to_band(s_textlayer_battery, status_band, "BT OFF", s_font_status);

  text_layer_set_text(s_textlayer_time, s_time_buffer);
  text_layer_set_text(s_textlayer_date, s_date_buffer);
  text_layer_set_text(s_textlayer_ampm, s_ampm_buffer);
  text_layer_set_text(s_textlayer_battery, s_battery_buffer);
  text_layer_set_text(s_textlayer_bluetooth, "BT OFF");
}

static void destroy_ui(void) {
  text_layer_destroy(s_textlayer_date);
  text_layer_destroy(s_textlayer_time);
  text_layer_destroy(s_textlayer_battery);
  text_layer_destroy(s_textlayer_bluetooth);
  text_layer_destroy(s_textlayer_ampm);
  fonts_unload_custom_font(s_font_time);
  window_destroy(s_window);
}

static void display_bt_layer(bool connected) {
  text_layer_set_text(s_textlayer_bluetooth, connected ? "BT ON" : "BT OFF");
}

void init_info() {
  initialise_ui();
  connection_service_subscribe((ConnectionHandlers) {
    .pebble_app_connection_handler = display_bt_layer
  });
}

void deinit_info() {
  connection_service_unsubscribe();
  destroy_ui();
}

void show_info(void) {

  //initial bluetooth info
  display_bt_layer(connection_service_peek_pebble_app_connection());

  //initial time info
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  set_info_time(t);

  window_stack_push(s_window, true);
}

void hide_info(void) {
  window_stack_remove(s_window, true);
}

void set_info_time(struct tm *tick_time) {

  // Format into a local copy so we never mutate the struct tm the caller
  // (the tick timer service) owns.
  struct tm local_tm = *tick_time;

  //time
  if (clock_is_24h_style()) {
    strftime(s_time_buffer, sizeof(s_time_buffer), "%H:%M", &local_tm);
    s_ampm_buffer[0] = '\0';
  } else {
    strftime(s_time_buffer, sizeof(s_time_buffer), "%I:%M", &local_tm);
    // The time font carries only digits and a colon, so AM/PM is derived here
    // and shown in the status row, which has a font with letters and space to
    // spare. That keeps the clock itself as large as the screen allows.
    strncpy(s_ampm_buffer, local_tm.tm_hour < 12 ? "AM" : "PM", sizeof(s_ampm_buffer));
  }
  layer_mark_dirty(text_layer_get_layer(s_textlayer_time));
  layer_mark_dirty(text_layer_get_layer(s_textlayer_ampm));

  //date
  char date[sizeof(s_date_buffer)];
  strftime(date, sizeof(date), "%a %b %d %Y", &local_tm);
  if (strcmp(date, s_date_buffer) != 0) {
    strncpy(s_date_buffer, date, sizeof(s_date_buffer) - 1);
    s_date_buffer[sizeof(s_date_buffer) - 1] = '\0';
    apply_date_font();
    layer_mark_dirty(text_layer_get_layer(s_textlayer_date));
  }

  snprintf(s_battery_buffer, sizeof(s_battery_buffer), "%d%%", battery_state_service_peek().charge_percent);
  layer_mark_dirty(text_layer_get_layer(s_textlayer_battery));
}
