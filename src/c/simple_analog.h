#pragma once
#include "pebble.h"

// The original hand geometry was tuned for a 144x168 screen with a
// half-length of 50px. Every other platform screen size scales from that
// baseline so the "frame" hands keep the same proportions everywhere.
#define HAND_BASE_SCREEN_DIM 144
#define HAND_BASE_HALF_LENGTH 50
#define HAND_BASE_MINUTE_SHAFT 3
#define HAND_BASE_HOUR_SHAFT 5

static GPoint s_minute_hand_points[8];
static GPoint s_hour_hand_points[8];
static GPoint s_second_hand_points[7];

static GPathInfo MINUTE_HAND_POINTS;
static GPathInfo HOUR_HAND_POINTS;
static GPathInfo SECOND_HAND_POINTS;

// Builds the three hand GPathInfos, scaled proportionally to the given
// window bounds so every platform (aplite through gabbro) renders the same
// "frame" look at the right size.
static void build_hand_paths(GRect bounds) {
  int16_t screen_dim = bounds.size.w < bounds.size.h ? bounds.size.w : bounds.size.h;
  int16_t half = (int16_t)(((int32_t)screen_dim * HAND_BASE_HALF_LENGTH) / HAND_BASE_SCREEN_DIM);

  int16_t minute_shaft = (int16_t)(((int32_t)half * HAND_BASE_MINUTE_SHAFT) / HAND_BASE_HALF_LENGTH);
  if (minute_shaft < 2) minute_shaft = 2;

  int16_t hour_shaft = (int16_t)(((int32_t)half * HAND_BASE_HOUR_SHAFT) / HAND_BASE_HALF_LENGTH);
  if (hour_shaft < 3) hour_shaft = 3;

  s_minute_hand_points[0] = GPoint(-minute_shaft, 0);
  s_minute_hand_points[1] = GPoint(minute_shaft, 0);
  s_minute_hand_points[2] = GPoint(minute_shaft, -half);
  s_minute_hand_points[3] = GPoint(half, -half);
  s_minute_hand_points[4] = GPoint(half, half);
  s_minute_hand_points[5] = GPoint(-half, half);
  s_minute_hand_points[6] = GPoint(-half, -half);
  s_minute_hand_points[7] = GPoint(-minute_shaft, -half);
  MINUTE_HAND_POINTS = (GPathInfo) { 8, s_minute_hand_points };

  s_hour_hand_points[0] = GPoint(-hour_shaft, -half);
  s_hour_hand_points[1] = GPoint(-hour_shaft, 0);
  s_hour_hand_points[2] = GPoint(hour_shaft, 0);
  s_hour_hand_points[3] = GPoint(hour_shaft, -half);
  s_hour_hand_points[4] = GPoint(half, -half);
  s_hour_hand_points[5] = GPoint(half, half);
  s_hour_hand_points[6] = GPoint(-half, half);
  s_hour_hand_points[7] = GPoint(-half, -half);
  HOUR_HAND_POINTS = (GPathInfo) { 8, s_hour_hand_points };

  s_second_hand_points[0] = GPoint(0, -half);
  s_second_hand_points[1] = GPoint(0, 0);
  s_second_hand_points[2] = GPoint(0, -half);
  s_second_hand_points[3] = GPoint(half, -half);
  s_second_hand_points[4] = GPoint(half, half);
  s_second_hand_points[5] = GPoint(-half, half);
  s_second_hand_points[6] = GPoint(-half, -half);
  SECOND_HAND_POINTS = (GPathInfo) { 7, s_second_hand_points };
}
