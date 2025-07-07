/** @file hw_config.h
 *
 * @brief Hardware configuration file.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __HW_CONFIG_H__
#define __HW_CONFIG_H__

#ifdef __cplusplus
extern "C"
{
#endif

// TODO: Refactor with ..._PIN
#define MIC_WS 15
#define MIC_SD 32
#define MIC_SCK 14

#define SPK_WS 22
#define SPK_SD 25
#define SPK_SCK 26

#define RGB_LED_RED_PIN 4
#define RGB_LED_GREEN_PIN 2
#define RGB_LED_BLUE_PIN 0

#define BTN_GREEN 19
#define BTN_RED 18

#ifdef __cplusplus
}
#endif

#endif /* __HW_CONFIG_H__ */
