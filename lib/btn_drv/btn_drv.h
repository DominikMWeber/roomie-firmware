/** @file btn_drv.h
 *
 * @brief HAL driver for button inputs with GPIO interface and debouncing logic.
 * This module uses timer interrupts for debouncing, since debouncing relies on time to filter out the bounces.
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

    /* ###### Global defines and switches ###### */

    /* ###### Global variables and structs ###### */

    /* ###### Header functions ###### */

#ifdef __cplusplus
}
#endif

#endif /* __BTN_DRV__H__ */
