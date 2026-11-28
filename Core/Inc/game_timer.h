/**
 * @file game_timer.h
 * @author Hayden Schultz, Frank Santen
 * @brief TIM2-based 1 ms system tick for the Guitar Hero game.
 */
 #ifndef GAME_TIMER_H
 #define GAME_TIMER_H

 #include <stdint.h>
 #include <stdbool.h>

 #define TIMER_TICK_HZ 1000U // interrupt rate
 #define FRAME_MS 33U // ~30fps display refresh

 /** Configure TIM2 for a 1kHz update interrupt, and start it. */
 void timer_init(void);

 /** Milliseconds since timer_init(). Wraps after ~49 days */
 uint32_t timer_ms(void);

 /** True once per FRAME_MS; clears itself once read */
 bool timer_frame_due(void);

 /** True once per ms tick; clears itself once read */
 bool timer_tick_due(void);

 #endif