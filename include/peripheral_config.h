/** @file peripheral_config.h
 *
 * @brief Peripheral configuration file. Keeps track of all the used peripheral ressources.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __PERIPHERAL_CONFIG_H__
#define __PERIPHERAL_CONFIG_H__

#ifdef __cplusplus
extern "C"
{
#endif

/* TODO: +++ Put all ESP32 peripherals (Timer, I2S, GPIOs) here */

/* Configuration for I2S Ports */
#define I2S_MIC_PORT I2S_NUM_0
#define I2S_SPK_PORT I2S_NUM_1

/* I2S Microphone */
#define MIC_WS_PIN 15
#define MIC_SD_PIN 32
#define MIC_SCK_PIN 14

/*  I2S Speaker */
#define SPK_WS_PIN 22
#define SPK_SD_PIN 25
#define SPK_SCK_PIN 26
#define SPK_GAIN_PIN 27

/* Configuration for RGB LED*/
#define RGB_LED_RED_PIN 4
#define RGB_LED_GREEN_PIN 2
#define RGB_LED_BLUE_PIN 0

/* Configuration for Buttons */
#define BTN_GREEN_PIN 16
#define BTN_RED_PIN 17

/* Configuration for SD Card Reader via SPI */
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
