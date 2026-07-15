// persistent storage keys (separate namespace from AppMessage/Clay keys)
#define PERSIST_KEY_IS_DIGITAL_WATCH_DISPLAYED 0
#define PERSIST_KEY_DIGITAL_WATCH 1
#define PERSIST_KEY_SHOW_SECOND_HAND 2

// Types of digital screen display/persistence
#define KEY_DIGITAL_WATCH_NORMAL 0
#define KEY_DIGITAL_WATCH_STICKY 1
#define KEY_DIGITAL_WATCH_DISABLED 2

#include "simple_analog.h"
#include "info.h"

#include "pebble.h"

#include "string.h"
#include "stdlib.h"

Layer * hands_layer;

static GPath *minute_arrow;
static GPath *hour_arrow;
static GPath *second_arrow;
Window *window;

static AppTimer *app_timer;


static bool bInfoDisplayed = false;
static int8_t iDigitalWatch = KEY_DIGITAL_WATCH_NORMAL;  
static bool bShowSecondHand = false; 


static void hands_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);

  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  
  // Hours 
 #ifdef PBL_COLOR
    graphics_context_set_stroke_color(ctx, GColorGreen);
    graphics_context_set_stroke_width(ctx, 2);
 #else
    graphics_context_set_stroke_color(ctx, GColorWhite);
 #endif
 
 gpath_rotate_to(hour_arrow, (TRIG_MAX_ANGLE * (((t->tm_hour % 12) * 6) + (t->tm_min / 10))) / (12 * 6));    
 gpath_draw_outline(ctx, hour_arrow);
  
  
  // Minutes
  #ifdef PBL_COLOR
    graphics_context_set_stroke_color(ctx, GColorYellow);
    graphics_context_set_stroke_width(ctx, 2);
  #else
    graphics_context_set_stroke_color(ctx, GColorWhite);
  #endif
 
 gpath_rotate_to(minute_arrow, TRIG_MAX_ANGLE * t->tm_min / 60);    
 gpath_draw_outline(ctx, minute_arrow);
  
  
 if (bShowSecondHand) {
   
      #ifdef PBL_COLOR
        graphics_context_set_stroke_color(ctx, GColorWhite);
        graphics_context_set_stroke_width(ctx, 1);
      #else
        graphics_context_set_stroke_color(ctx, GColorWhite);
      #endif
   
    gpath_rotate_to(second_arrow, TRIG_MAX_ANGLE * t->tm_sec / 60);
    gpath_draw_outline(ctx, second_arrow);
  }
  
  // dot in the middle, scaled to screen size like the hands
  int16_t screen_dim = bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h;
  GPoint dot_center = GPoint(bounds.size.w / 2, bounds.size.h / 2);

  #ifdef PBL_COLOR
    graphics_context_set_fill_color(ctx, GColorRed);
    graphics_fill_circle(ctx, dot_center, (screen_dim * 8) / HAND_BASE_SCREEN_DIM);
    graphics_context_set_fill_color(ctx, GColorDarkCandyAppleRed);
    graphics_fill_circle(ctx, dot_center, (screen_dim * 3) / HAND_BASE_SCREEN_DIM);
  #else
    graphics_context_set_fill_color(ctx, GColorWhite);
    graphics_fill_circle(ctx, dot_center, (screen_dim * 4) / HAND_BASE_SCREEN_DIM);
  #endif

}

static void handle_minute_tick(struct tm *tick_time, TimeUnits units_changed) {
  layer_mark_dirty(hands_layer);
  
  if (units_changed & MINUTE_UNIT) {
    set_info_time(tick_time);
  }  
}



// Clay may send a tuple as an int (toggle) or a cstring (select) depending
// on the input type, so accept either instead of assuming one.
static int tuple_to_int(Tuple *t) {
  if (t->type == TUPLE_CSTRING) {
    return atoi(t->value->cstring);
  }
  return (int)t->value->int32;
}

static void in_recv_handler(DictionaryIterator *iterator, void *context) {
  Tuple *t = dict_read_first(iterator);

  while (t)  {

    if (t->key == MESSAGE_KEY_ShowSecondHand) {

        tick_timer_service_unsubscribe();

        if (tuple_to_int(t) == 1) {
           tick_timer_service_subscribe(SECOND_UNIT, handle_minute_tick);
           persist_write_bool(PERSIST_KEY_SHOW_SECOND_HAND, true);
           bShowSecondHand = true;
        } else {
           tick_timer_service_subscribe(MINUTE_UNIT, handle_minute_tick);
           persist_write_bool(PERSIST_KEY_SHOW_SECOND_HAND, false);
           bShowSecondHand = false;
        }

    } else if (t->key == MESSAGE_KEY_DigitalWatch) {

         iDigitalWatch = tuple_to_int(t);
         persist_write_int(PERSIST_KEY_DIGITAL_WATCH, iDigitalWatch);

         if ((iDigitalWatch == KEY_DIGITAL_WATCH_NORMAL || iDigitalWatch == KEY_DIGITAL_WATCH_DISABLED) && bInfoDisplayed) {
            hide_info();
            bInfoDisplayed = false;
         }

    }

    t = dict_read_next(iterator);
  
  }
}



// when info window is autoclosing: reset timer and close window
static void  auto_close_info_window(void *data){
    app_timer = NULL;
    hide_info();
    bInfoDisplayed = false;
}


// when watch is shaken or tapped
static void accel_tap_handler(AccelAxisType axis, int32_t direction)
{
  
  if (iDigitalWatch == KEY_DIGITAL_WATCH_DISABLED) return; // if digital watch disabled - dont do anything on tap
  
  if (iDigitalWatch == KEY_DIGITAL_WATCH_STICKY) { // if we need to stick digital time until another shake
    
    if (bInfoDisplayed) {
      hide_info();
      bInfoDisplayed = false;
    } else {
      show_info();
      bInfoDisplayed = true;
    }
    
  } else { // if digital time need to autoclose
  
    // if info already being displayed - don't do anything
    if (bInfoDisplayed) return;
    
    // stop existing timer if its running
  	if (app_timer != NULL) {
  		app_timer_cancel(app_timer);
  	}
  	
    // show info window and start timer to hide it
    bInfoDisplayed = true;
  	show_info();
  	app_timer = app_timer_register(3000, auto_close_info_window, NULL);
  }
}



static void window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // init hands
  hands_layer = layer_create(bounds);
  layer_set_update_proc(hands_layer, hands_update_proc);
  layer_add_child(window_layer, hands_layer);
    
}

static void window_unload(Window *window) {
  layer_destroy(hands_layer);
}

static void init(void) {
  setlocale(LC_ALL, "");
  window = window_create();
    
  #ifdef PBL_COLOR
    window_set_background_color(window, GColorOxfordBlue);
  #else
    window_set_background_color(window, GColorBlack);
  #endif  
  
  window_set_window_handlers(window, (WindowHandlers) {
    .load = window_load,
    .unload = window_unload,
  });


  // init hand paths, scaled to this platform's screen size
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  build_hand_paths(bounds);
  minute_arrow = gpath_create(&MINUTE_HAND_POINTS);
  hour_arrow = gpath_create(&HOUR_HAND_POINTS);
  second_arrow = gpath_create(&SECOND_HAND_POINTS);

  GPoint center = grect_center_point(&bounds);

  gpath_move_to(minute_arrow, center);
  gpath_move_to(hour_arrow, center);
  gpath_move_to(second_arrow, center);
  
  app_message_register_inbox_received((AppMessageInboxReceived) in_recv_handler);
  app_message_open(64, 16);


  bShowSecondHand = persist_read_bool(PERSIST_KEY_SHOW_SECOND_HAND);
  if (bShowSecondHand) {
    tick_timer_service_subscribe(SECOND_UNIT, handle_minute_tick);
  } else {
    tick_timer_service_subscribe(MINUTE_UNIT, handle_minute_tick);
  }
  
  accel_tap_service_subscribe(&accel_tap_handler);
  
  // Push the window onto the stack
  window_stack_push(window, true);
  
  // restore state we were in before watch unloaded (only in "sticky digital" mode)
  iDigitalWatch = persist_read_int(PERSIST_KEY_DIGITAL_WATCH);
  bInfoDisplayed = persist_read_bool(PERSIST_KEY_IS_DIGITAL_WATCH_DISPLAYED);
  if (iDigitalWatch == KEY_DIGITAL_WATCH_STICKY && bInfoDisplayed) {
     show_info();
  }
   
}

static void deinit(void) {
  
  app_message_deregister_callbacks();
  
  // remember what state we were in when watch unloaded (only in "sticky digital" mode)
  if (iDigitalWatch == KEY_DIGITAL_WATCH_STICKY) {
    persist_write_bool(PERSIST_KEY_IS_DIGITAL_WATCH_DISPLAYED, bInfoDisplayed);
  }
  
  if (app_timer != NULL) {
		app_timer_cancel(app_timer);
	}  
  
  gpath_destroy(minute_arrow);
  gpath_destroy(hour_arrow);
  gpath_destroy(second_arrow);
  
  tick_timer_service_unsubscribe();
  accel_tap_service_unsubscribe();
  window_destroy(window);
}

int main(void) {
  init_info();
  init();
  app_event_loop();
  deinit();
  deinit_info();
}
