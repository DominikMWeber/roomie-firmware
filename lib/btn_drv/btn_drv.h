/** @file btn_drv.h
 *
 * @brief HAL driver for button inputs with GPIO interface and debouncing logic.
 * This module uses a timer interrupt for debouncing, since debouncing relies on time to filter out the bounces.
 *
 * "Never connect an undebounced switch to an interrupt pin." - Jack Ganssle
 * URL: https://www.ganssle.com/debouncing-pt2.htm (accessed 2025-07-08)
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#ifndef __BTN_DRV__H__
#define __BTN_DRV__H__

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h>

    /* ###### Global defines and switches ###### */
#define BTN_DRV_OK 0
#define BTN_DRV_ERROR -1

#define BTN_DRV_INPUT_PULLUP 0
#define BTN_DRV_INPUT_PULLDOWN 1

    // TODO: Add timer instance define here.

    /* ###### Global variables and structs ###### */
    /**
     * @brief Struct for configuring the button driver instance.
     */
    typedef struct
    {
        int btn_pin;      ///< GPIO pin for button
        bool active_low;  ///< True, if button pulls to GND
        uint8_t pull_mode ///< Use BTN_DRV_INPUT_PULLUP or BTN_DRV_INPUT_PULLDOWN

    } btn_drv_config_t;

    /**
     * @brief Struct for handling the button driver instance.
     */
    typedef struct
    {
        // TODO.
    } btn_drv_t;

    /* ###### Header functions ###### */

    /**
     * @brief   Opens and configures the button driver.
     *          Copies relevant configuration fields to the driver instance struct.
     *
     *          NOTE: The first initialization of a button driver also initializes and launches a timer instance for debouncing.
     *
     * @param[out]  dev  Driver instance struct
     * @param[in]   cfg  Configuration struct
     *
     * @return  Error code (0 or -1)
     */
    int btn_drv_open(btn_drv_t *dev, const btn_drv_config_t *cfg);

    /**
     * @brief   Closes the button driver.
     *
     *          NOTE: The last closing of a button driver also deinitializes and stops the timer instance for debouncing.
     *
     * @param[in]  dev Driver instance struct
     *
     * @return  Error code (0 or -1)
     */
    int mic_drv_i2s_close(const btn_drv_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __BTN_DRV__H__ */
