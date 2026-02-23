/**
 * Animation Test
 *
 * Standalone app that loops the train PDC animation on the watch.
 * Train arrives from the right, stops at center, departs to the left, repeats.
 */

#include <pebble.h>

// Train PDC dimensions (from SVG viewBox)
#define TRAIN_HEAD_WIDTH 400
#define TRAIN_CAR_WIDTH 410
#define TRAIN_TAIL_WIDTH 400
#define TRAIN_HEIGHT 110
#define TRAIN_TOTAL_WIDTH (TRAIN_HEAD_WIDTH + TRAIN_CAR_WIDTH + TRAIN_TAIL_WIDTH)

// Animation timing constants
#define ANIM_FRAME_MS 33         // ~30fps
#define ARRIVAL_ENTER_MS 1000    // Time to ease-in from right
#define ARRIVAL_WAIT_MS 1000     // Time to wait at center
#define ARRIVAL_EXIT_MS 1000     // Time to ease-out to left
#define LOOP_PAUSE_MS 500        // Pause before restarting

static Window *s_window;

// PDC train images
static GDrawCommandImage *s_train_head;
static GDrawCommandImage *s_train_car;
static GDrawCommandImage *s_train_tail;

// Animation layer and state
static Layer *s_train_layer;
static AppTimer *s_anim_timer;
static int16_t s_train_x;
static int16_t s_train_target_x;
static int16_t s_train_start_x;
static uint32_t s_frame_count;
static uint32_t s_anim_start_time;
static uint32_t s_anim_duration;
static int s_anim_phase;
static GRect s_train_layer_frame;

// Easing function: ease-out (decelerate) - cubic
static int16_t ease_out(int16_t start, int16_t end, uint32_t elapsed, uint32_t duration) {
  if (elapsed >= duration) return end;
  int32_t t = (elapsed * 1000) / duration;
  int32_t inv_t = 1000 - t;
  int32_t factor = 1000 - ((inv_t * inv_t * inv_t) / 1000000);
  return start + ((end - start) * factor) / 1000;
}

// Easing function: ease-in (accelerate) - cubic
static int16_t ease_in(int16_t start, int16_t end, uint32_t elapsed, uint32_t duration) {
  if (elapsed >= duration) return end;
  int32_t t = (elapsed * 1000) / duration;
  int32_t factor = (t * t * t) / 1000000;
  return start + ((end - start) * factor) / 1000;
}

// Forward declarations
static void anim_timer_callback(void *context);
static void start_animation(void);

// Draw the train at current position
static void train_layer_draw(Layer *layer, GContext *ctx) {
  if (!s_train_head || !s_train_car || !s_train_tail) return;

  GRect bounds = layer_get_bounds(layer);

  // Fill background with white
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // Position train vertically
#if defined(PBL_PLATFORM_EMERY) || defined(PBL_PLATFORM_CHALK)
  int train_y = (bounds.size.h - TRAIN_HEIGHT) / 2;
#else
  int train_y = (bounds.size.h - TRAIN_HEIGHT) / 2 + 5;
#endif

  // Draw train parts at current x position
  GPoint head_origin = GPoint(s_train_x, train_y);
  GPoint car_origin = GPoint(s_train_x + TRAIN_HEAD_WIDTH, train_y);
  GPoint tail_origin = GPoint(s_train_x + TRAIN_HEAD_WIDTH + TRAIN_CAR_WIDTH, train_y);

  gdraw_command_image_draw(ctx, s_train_head, head_origin);
  gdraw_command_image_draw(ctx, s_train_car, car_origin);
  gdraw_command_image_draw(ctx, s_train_tail, tail_origin);
}

// Start next phase of the animation loop
static void start_next_anim_phase(void) {
  GRect bounds = s_train_layer_frame;
  int16_t screen_center_x = (bounds.size.w - TRAIN_TOTAL_WIDTH) / 2;
  int16_t off_left = -TRAIN_TOTAL_WIDTH - 50;

  s_anim_phase++;
  s_anim_start_time = 0;

  switch (s_anim_phase) {
    case 1:  // Wait phase - hold at center
      s_train_x = screen_center_x;
      s_anim_duration = ARRIVAL_WAIT_MS;
      layer_mark_dirty(s_train_layer);
      s_anim_timer = app_timer_register(ANIM_FRAME_MS, anim_timer_callback, NULL);
      return;
    case 2:  // Exit phase (ease-in to accelerate out)
      s_train_start_x = screen_center_x;
      s_train_target_x = off_left;
      s_anim_duration = ARRIVAL_EXIT_MS;
      break;
    default:  // Animation complete - loop after pause
      s_anim_timer = app_timer_register(LOOP_PAUSE_MS, (AppTimerCallback)start_animation, NULL);
      return;
  }

  s_anim_timer = app_timer_register(ANIM_FRAME_MS, anim_timer_callback, NULL);
}

// Animation timer callback - updates train position
static void anim_timer_callback(void *context) {
  if (!s_train_layer) return;

  s_frame_count++;
  uint32_t elapsed = s_frame_count * ANIM_FRAME_MS;

  if (s_anim_start_time == 0) {
    s_anim_start_time = elapsed;
  }
  uint32_t phase_elapsed = elapsed - s_anim_start_time;

  // Check if phase is complete
  if (phase_elapsed >= s_anim_duration) {
    start_next_anim_phase();
    return;
  }

  // Update position based on current phase
  switch (s_anim_phase) {
    case 0:  // Enter phase (ease-out to decelerate)
      s_train_x = ease_out(s_train_start_x, s_train_target_x, phase_elapsed, s_anim_duration);
      break;
    case 1:  // Wait phase - position stays constant
      break;
    case 2:  // Exit phase (ease-in to accelerate)
      s_train_x = ease_in(s_train_start_x, s_train_target_x, phase_elapsed, s_anim_duration);
      break;
  }

  layer_mark_dirty(s_train_layer);
  s_anim_timer = app_timer_register(ANIM_FRAME_MS, anim_timer_callback, NULL);
}

// Start (or restart) the full animation cycle
static void start_animation(void) {
  if (!s_train_layer) return;

  if (s_anim_timer) {
    app_timer_cancel(s_anim_timer);
    s_anim_timer = NULL;
  }

  GRect bounds = s_train_layer_frame;
  int16_t screen_center_x = (bounds.size.w - TRAIN_TOTAL_WIDTH) / 2;
  int16_t off_right = bounds.size.w + 50;

  s_anim_phase = 0;
  s_train_start_x = off_right;
  s_train_target_x = screen_center_x;
  s_train_x = off_right;
  s_anim_duration = ARRIVAL_ENTER_MS;
  s_anim_start_time = 0;
  s_frame_count = 0;

  layer_set_hidden(s_train_layer, false);
  layer_mark_dirty(s_train_layer);

  s_anim_timer = app_timer_register(ANIM_FRAME_MS, anim_timer_callback, NULL);
}

static void prv_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Load train PDC images
  s_train_head = gdraw_command_image_create_with_resource(RESOURCE_ID_TRAIN_HEAD);
  s_train_car = gdraw_command_image_create_with_resource(RESOURCE_ID_TRAIN_CAR);
  s_train_tail = gdraw_command_image_create_with_resource(RESOURCE_ID_TRAIN_TAIL);

  // Create full-screen train animation layer
  s_train_layer_frame = bounds;
  s_train_layer = layer_create(bounds);
  layer_set_update_proc(s_train_layer, train_layer_draw);
  layer_add_child(window_layer, s_train_layer);

  // Start the looping animation
  start_animation();
}

static void prv_window_unload(Window *window) {
  if (s_anim_timer) {
    app_timer_cancel(s_anim_timer);
    s_anim_timer = NULL;
  }

  gdraw_command_image_destroy(s_train_head);
  gdraw_command_image_destroy(s_train_car);
  gdraw_command_image_destroy(s_train_tail);
  layer_destroy(s_train_layer);

  s_train_head = NULL;
  s_train_car = NULL;
  s_train_tail = NULL;
  s_train_layer = NULL;
}

static void prv_init(void) {
  s_window = window_create();
  window_set_window_handlers(s_window, (WindowHandlers) {
    .load = prv_window_load,
    .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);
}

static void prv_deinit(void) {
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
