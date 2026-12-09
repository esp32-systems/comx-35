// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      sound.c
//      Purpose :   PWM audio output : GPIO 26 (left) and 27 (right), both PWM slice 5, go
//                  to the headphone socket and the PAM8003 amplifier. The PWM wrap
//                  interrupt, on core 0, sends each stereo sample from the source to them, 13 bits.
//      Date :      7th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk)
//
// *******************************************************************************************
// *******************************************************************************************

#ifndef RUNTIME                                                                     // The runtime has its own, using SDL.

#include "common_module.h"
#include "dvi_module.h"
#include "sound_module.h"
#include "sound_module_local.h"

#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "hardware/irq.h"
#include "hardware/timer.h"

/**
 * @brief      Returns the sample rate of the underlying hardware
 *
 * @return     Samples a second
 */
int SNDGetSampleFrequency(void) {
    return clock_get_hz(clk_sys) / SAMPLE_DIVIDER / (SAMPLE_WRAP + 1);
}

static volatile bool _muted = false;                                                 // Silent, the source not called.
static volatile SNDSOURCE _source = NULL;                                           // What is played.

/**
 * @brief      Set the sample source.
 *
 * @param[in]  source  The source, NULL for silence.
 */
void SNDSetSource(SNDSOURCE source) {
    _source = source;
}

/**
 * @brief      Mute the sound, not calling the source (its time stands still), or start it again.
 *
 * @param[in]  mute  true to mute
 */
void SNDMute(bool mute) {
    _muted = mute;
}

/**
 * @brief      PWM Interrupt handler : the next stereo sample to the outputs.
 */
static void KEEPINRAM(_SNDInterrupt)(void) {
    uint slice = pwm_gpio_to_slice_num(AUDIO_PIN_L);
    pwm_clear_irq(slice);                                                           // Acknowledge interrupt
    SNDSOURCE source = _source;
    if (_muted || source == NULL) {
        pwm_set_both_levels(slice,(SAMPLE_WRAP + 1) / 2,(SAMPLE_WRAP + 1) / 2);     // Silence is the middle level.
        return;
    }
    int16_t left,right;
    source(&left,&right);
    pwm_set_both_levels(slice,(left >> 3) + (SAMPLE_WRAP + 1) / 2,                  // 16 bit signed to 13 bit : left and right
                              (right >> 3) + (SAMPLE_WRAP + 1) / 2);                // are A and B of the slice.
}

/**
 * @brief      Set a pin as an output
 */
static void _SNDOutput(int pin,bool level) {
    gpio_init(pin);
    gpio_put(pin,level);
    gpio_set_dir(pin,GPIO_OUT);
}

/**
 * @brief      Initialise the whole sound system, all channels off.
 */
void SNDInitialise(void) {
    static bool isInitialised = false;
    if (isInitialised) return;
    isInitialised = true;
    DVIInitialise();                                                                // The sample rate depends on the clock speed.

    _SNDOutput(AUDIO_AMP_VOLUME,false);                                             // Amplifier at full volume,
    _SNDOutput(AUDIO_AMP_SHUTDOWN,false);                                           // and on (it mutes itself if headphones are plugged in).

    gpio_set_function(AUDIO_PIN_L,GPIO_FUNC_PWM);
    gpio_set_function(AUDIO_PIN_R,GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(AUDIO_PIN_L);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config,SAMPLE_DIVIDER);
    pwm_config_set_wrap(&config,SAMPLE_WRAP);
    pwm_init(slice,&config,false);
    pwm_set_both_levels(slice,(SAMPLE_WRAP+1)/2,(SAMPLE_WRAP+1)/2);                 // Silence is the middle level.

    pwm_clear_irq(slice);                                                           // Interrupt at the end of each PWM cycle,
    pwm_set_irq_enabled(slice,true);                                                // on this core (core 0, as core 1 draws the display).
    irq_set_exclusive_handler(PWM_DEFAULT_IRQ_NUM(),_SNDInterrupt);
    irq_set_enabled(PWM_DEFAULT_IRQ_NUM(),true);
    pwm_set_enabled(slice,true);
}

#endif
