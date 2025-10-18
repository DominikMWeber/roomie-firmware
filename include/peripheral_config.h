/** @file peripheral_config.h
 *
 * @brief Peripheral configuration file. Keeps track of all the used peripheral ressources.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __PERIPHERAL_CONFIG_H__
#define __PERIPHERAL_CONFIG_H__
#include "driver/adc.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define ROLE_SENDER
// #define ROLE_RECEIVER

// TODO: +++ Put all ESP32 peripherals (Timer, I2S, GPIOs) here
// TODO: + Refactor defines with ..._PIN
#define USE_MIC_BACKEND_ADC 0 // Use I2S microphone instead of ADC mic.

#define MIC_ADC_UNIT ADC_UNIT_1
#define MIC_ADC_CHANNEL ADC1_CHANNEL_6 // GPIO34

/* Configuration for I2S Microphone */
#define USE_MIC_BACKEND_I2S 1 // Use I2S microphone instead of ADC mic.
#define MIC_WS 15
#define MIC_SD 32
#define MIC_SCK 14

#define SPK_WS 22
#define SPK_SD 25
#define SPK_SCK 26

#define RGB_LED_RED_PIN 4
#define RGB_LED_GREEN_PIN 2
#define RGB_LED_BLUE_PIN 0

#define BTN_GREEN 16
#define BTN_RED 17

// TODO: + Be aware that the current Arduino code uses the standard VSPI pins for the SD card (see comments below).
// When porting to ESP IDF, these pins should be defined here.
// #define SD_SPI_MOSI_PIN 23
// #define SD_SPI_MISO_PIN 19
// #define SD_SPI_SCK_PIN 18
#define SD_SPI_CS_PIN 5

#ifdef __cplusplus
}
#endif

#endif /* __PERIPHERAL_CONFIG_H__ */
