#include "game_timer.h"
#include "stm32h533xx.h"
#include "stm32h5xx.h"

// Shared state: volatile because ISR changes it outside of main loop
static volatile uint32_t ms_count = 0;
static volatile bool tick_flag = false;
static volatile bool frame_flag = false;

void timer_init(void) {
    // Start clock
    RCC->APB1LENR |= RCC_APB1LENR_TIM2EN;
    (void)RCC->APB1LENR;

    // Stop the counter while configuring
    TIM2->CR1 = 0;

    // Timebase: 32 MHz clk / (31+1) = 1MHz tick; 1MHz / (999+1) = 1kHz interrupt
    TIM2->PSC = 31;
    TIM2->ARR = 999;
    TIM2->CNT = 0;

    // Force update event to load PSC, clear UIF so ISR doesn't immediately fire
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR = ~TIM_SR_UIF;

    // Enable the update interrupt in the timer and in the NVIC
    TIM2->DIER |= TIM_DIER_UIE;
    NVIC_SetPriority(TIM2_IRQn, 2);
    NVIC_EnableIRQ(TIM2_IRQn);

    // Start
    TIM2->CR1 |= TIM_CR1_CEN;
}

void TIM2_IRQHandler(void) {
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR = ~TIM_SR_UIF; // Clear

        ms_count++;
        tick_flag = true;
        
        if (ms_count % FRAME_MS == 0) {
            frame_flag = true;
        }

        if (ms_count % 500 == 0) GPIOC->ODR ^= GPIO_ODR_OD5;
    }
}

// Accessors

uint32_t timer_ms(void) {
    return ms_count;
}

bool timer_tick_due(void) {
    if (!tick_flag) return false;
    tick_flag = false;
    return true;
}

bool timer_frame_due(void) {
    if (!frame_flag) return false;
    frame_flag = false;
    return true;
}