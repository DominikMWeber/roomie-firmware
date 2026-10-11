/** @file peripheral_config.h
 *
 * @brief Peripheral configuration file. Keeps track of all the used peripheral
 * ressources.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __PERIPHERAL_CONFIG_H__
#define __PERIPHERAL_CONFIG_H__

#include "driver/i2s_types.h"
#include "logging/app_base_log.h"
#include "sd_drv/sd_drv.h"

/* TODO: +++ Put all ESP32 peripherals (Timer, I2S, GPIOs) here */

/* Configuration for I2S Ports */
#define I2S_MIC_PORT I2S_NUM_0
#define I2S_SPK_PORT I2S_NUM_1

/* I2S Microphone */
#define MIC_WS_PIN  1
#define MIC_SD_PIN  21
#define MIC_SCK_PIN 2

/*  I2S Speaker */
#define SPK_WS_PIN      17
#define SPK_SD_PIN      7
#define SPK_SCK_PIN     6
#define SPK_SD_MODE_PIN 18

/* ADC Volume Control via Potentiometer */
#define POT_ANALOG_V_PIN 4

/* Configuration for RGB PWM LED (legacy) */
// #define RGB_PWM_RED_PIN 4   // dummy pin, not connected on ESP32S3 board
// #define RGB_PWM_GREEN_PIN 5 // dummy pin, not connected on ESP32S3 board
// #define RGB_PWM_BLUE_PIN 14 // dummy pin, not connected on ESP32S3 board

/* Configuration for digitally controlled RGB LED */
#define RGB_LED_PIN 48

/* Configuration for Buttons */
#define BTN_GREEN_PIN 9
#define BTN_RED_PIN   8

/* Configuration SD Card Reader via SPI */
#define SD_SPI_MOSI_PIN    12
#define SD_SPI_MISO_PIN    13
#define SD_SPI_SCK_PIN     11
#define SD_SPI_CS_PIN      10
#define SD_CARD_DETECT_PIN 14

/* Single source of truth for the sd_drv config - there is exactly one
 * physical SD card slot on this board, shared by every caller (audio
 * playback, firmware update, ...). */
#define SD_DRV_CONFIG                                                          \
    ((sd_drv_config_t){                                                        \
        .miso_pin = SD_SPI_MISO_PIN,                                           \
        .mosi_pin = SD_SPI_MOSI_PIN,                                           \
        .clk_pin  = SD_SPI_SCK_PIN,                                            \
        .cs_pin   = SD_SPI_CS_PIN,                                             \
        .log =                                                                 \
            {                                                                  \
                .fn    = app_base_log,                                         \
                .tag   = "drv.sd.spi",                                         \
                .level = BASE_LOG_INFO,                                        \
            },                                                                 \
    })

/* Configuration for UDP audio stream */
#define AUDIO_STREAM_UDP_PORT 4210

#endif /* __PERIPHERAL_CONFIG_H__ */
