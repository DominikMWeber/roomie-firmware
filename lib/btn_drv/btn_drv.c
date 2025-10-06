// TODO: Use FreeRTOS tick interrupt for debouncing when porting to ESP32 IDF

/* ###### Includes ###### */
#include "btn_drv.h"

#include <stdint.h>

/* ###### Private defines ###### */
// TODO: Implement static array for all buttons to keep track of button count. Initialize timer on first button. Deinitalize timer on last button's deinit.

/* ###### Private functions ###### */

/* ###### Private variables ###### */

/* ###### Public function implementation ###### */

/* ###### Private functions implementation ###### */
/*
    NOTE: Call this function with a timer interrupt every 10 ms.
*/
// TODO: Use button device struct variables here.
int btn_drv_debounce()
{
    static uint16_t state = 0;                              // Current debounce status.
    state = (state << 1) | /* !rawkeypressed() | */ 0xe000; // TODO: Debounce 6 times for 60 ms.

    if (state == 0xf000)
    {
        return 1;
    }

    return 0;
}
