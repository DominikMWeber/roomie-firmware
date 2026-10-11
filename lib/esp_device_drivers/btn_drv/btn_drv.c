/* ###### Includes ###### */
#include "btn_drv.h"
#include "base_log.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/timers.h"
#include <stdint.h>

/* ###### Private defines ###### */
#define BTN_DRV_MAX_BUTTONS     8
#define BTN_DRV_TIMER_PERIOD_MS 10
#define BTN_DRV_DEBOUNCE_SAMPLES                                               \
    (BTN_DRV_DEBOUNCE_TIME_MS / BTN_DRV_TIMER_PERIOD_MS)

/* Pins excluded from button inputs (ESP32 strapping pins) */
static const int excluded_pins[] = {0, 2, 5, 12, 15};
static const int excluded_pins_count =
    sizeof(excluded_pins) / sizeof(excluded_pins[0]);

/* ###### Private functions ###### */
static void btn_drv_debounce_timer_callback(TimerHandle_t xTimer);
static int  btn_drv_init_debounce_timer(void);
static void btn_drv_deinit_debounce_timer(void);
static bool btn_drv_raw_key_pressed(const btn_drv_t* dev);
static void btn_drv_update_single_debounce(btn_drv_t* dev);
static bool btn_drv_is_valid_gpio_pin(int pin);
static int  btn_drv_init_mutex(void);
static void btn_drv_deinit_mutex(void);

/* ###### Private variables ###### */
static btn_drv_t*        button_instances[BTN_DRV_MAX_BUTTONS];
static uint8_t           button_count           = 0;
static TimerHandle_t     debounce_timer         = NULL;
static SemaphoreHandle_t btn_mutex              = NULL;
static volatile bool     debounce_update_needed = false;

/* ###### Public function implementation ###### */
int btn_drv_open(btn_drv_t* dev, const btn_drv_config_t* cfg)
{
    if (NULL == dev || NULL == cfg)
    {
        return BTN_DRV_ERROR;
    }

    /* Prevent double initialization */
    if (true == dev->initialized)
    {
        BASE_LOG(cfg->log, BASE_LOG_WARN, "Button already initialized");
        return BTN_DRV_OK;
    }

    /* Validate DEBOUNCE_SAMPLES is within safe range for 16-bit shift register
    logic Max safe value is 15 to avoid overflow in shift operations and mask
    comparisons */
    if (BTN_DRV_DEBOUNCE_SAMPLES > 15 || BTN_DRV_DEBOUNCE_SAMPLES < 1)
    {
        return BTN_DRV_ERROR;
    }

    if (false == btn_drv_is_valid_gpio_pin(cfg->gpio_pin))
    {
        return BTN_DRV_ERROR;
    }

    if (btn_drv_init_mutex() != BTN_DRV_OK)
    {
        return BTN_DRV_ERROR;
    }

    /* Thread-safe section */
    if (xSemaphoreTake(btn_mutex, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        return BTN_DRV_ERROR;
    }

    if (BTN_DRV_MAX_BUTTONS <= button_count)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "open: Max buttons (%d) already reached", BTN_DRV_MAX_BUTTONS);

        xSemaphoreGive(btn_mutex);

        return BTN_DRV_ERROR;
    }

    /* Initialize device structure */
    dev->gpio_pin                = cfg->gpio_pin;
    dev->active_low              = cfg->active_low;
    dev->log                     = cfg->log;
    dev->debounce_state_pressed  = 0x0000u;
    dev->debounce_state_released = 0x0000u;
    dev->current_state           = false;
    dev->previous_state          = false;
    dev->initialized             = false;

    /* Configure GPIO */
    gpio_config_t gpio_cfg = {
        .pin_bit_mask = (1ULL << cfg->gpio_pin),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = (cfg->pull_mode == BTN_DRV_INPUT_PULLUP)
                            ? GPIO_PULLUP_ENABLE
                            : GPIO_PULLUP_DISABLE,
        .pull_down_en = (cfg->pull_mode == BTN_DRV_INPUT_PULLDOWN)
                            ? GPIO_PULLDOWN_ENABLE
                            : GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE};

    if (gpio_config(&gpio_cfg) != ESP_OK)
    {
        BASE_LOG(cfg->log, BASE_LOG_ERROR,
                 "open: Failed configuring GPIO pin %d", cfg->gpio_pin);

        xSemaphoreGive(btn_mutex);

        return BTN_DRV_ERROR;
    }

    /* Initialize timer on first button */
    if (0 == button_count)
    {
        int ret = btn_drv_init_debounce_timer();
        if (ret != BTN_DRV_OK)
        {
            BASE_LOG(cfg->log, BASE_LOG_ERROR,
                     "open: Failed initializing debounce timer");

            gpio_reset_pin(cfg->gpio_pin);
            xSemaphoreGive(btn_mutex);

            return ret;
        }
    }

    /* Add to button instances array */
    button_instances[button_count] = dev;
    button_count++;
    dev->initialized = true;

    BASE_LOG(cfg->log, BASE_LOG_INFO,
             "open: GPIO pin %d initialized (active=%s, debounce=%u ms)",
             cfg->gpio_pin, cfg->active_low ? "low" : "high",
             BTN_DRV_DEBOUNCE_TIME_MS);

    xSemaphoreGive(btn_mutex);
    return BTN_DRV_OK;
}

int btn_drv_close(btn_drv_t* dev)
{
    if (NULL == dev || false == dev->initialized)
    {
        return BTN_DRV_ERROR;
    }

    /* Thread-safe section */
    if (xSemaphoreTake(btn_mutex, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        BASE_LOG(dev->log, BASE_LOG_ERROR,
                 "close: Failed to acquire mutex (timeout)");
        return BTN_DRV_ERROR;
    }

    /* Remove from button instances array */
    for (int i = 0; i < button_count; i++)
    {
        if (button_instances[i] == dev)
        {
            /* Shift remaining buttons down */
            for (int j = i; j < button_count - 1; j++)
            {
                button_instances[j] = button_instances[j + 1];
            }
            button_count--;
            break;
        }
    }

    /* Reset GPIO to default state */
    gpio_reset_pin(dev->gpio_pin);
    dev->initialized = false;

    BASE_LOG(dev->log, BASE_LOG_INFO, "close: GPIO pin %d closed",
             dev->gpio_pin);

    /* Deinitialize timer and mutex on last button */
    if (0 == button_count)
    {
        btn_drv_deinit_debounce_timer();
        xSemaphoreGive(btn_mutex);
        btn_drv_deinit_mutex();
    }
    else
    {
        xSemaphoreGive(btn_mutex);
    }

    return BTN_DRV_OK;
}

bool btn_drv_is_pressed(const btn_drv_t* dev)
{
    if (NULL == dev || false == dev->initialized)
    {
        return false;
    }

    return dev->current_state;
}

inline btn_drv_edge_t btn_drv_get_edges(btn_drv_t* dev)
{
    btn_drv_edge_t edges = {0, 0};

    if (NULL == dev || false == dev->initialized)
    {
        return edges;
    }

    bool cur  = dev->current_state;
    bool prev = dev->previous_state;

    edges.pressed_edge  = (cur && !prev);
    edges.released_edge = (!cur && prev);
    dev->previous_state = cur;

    return edges;
}

void btn_drv_update_debounce(void)
{
    /* Check if update is needed (set by timer callback) */
    if (false == debounce_update_needed)
    {
        return;
    }

    debounce_update_needed = false;

    /* Thread-safe debounce update */
    if (btn_mutex != NULL && xSemaphoreTake(btn_mutex, 0) == pdTRUE)
    {
        for (int i = 0; i < button_count; i++)
        {
            if (button_instances[i] != NULL)
            {
                btn_drv_update_single_debounce(button_instances[i]);
            }
        }
        xSemaphoreGive(btn_mutex);
    }
}

/* ###### Private functions implementation ###### */

/**
 * @brief Timer callback - sets debounce update flag (ISR-safe).
 * @param[in] xTimer Timer handle (unused)
 */
static void btn_drv_debounce_timer_callback(TimerHandle_t xTimer)
{
    /* Set flag for deferred processing - ISR safe */
    debounce_update_needed = true;
}

/**
 * @brief Initialize debounce timer on first button.
 * @return BTN_DRV_OK on success, BTN_DRV_ERROR on failure
 */
static int btn_drv_init_debounce_timer(void)
{
    if (NULL == debounce_timer)
    {
        debounce_timer =
            xTimerCreate("btn_debounce", pdMS_TO_TICKS(BTN_DRV_TIMER_PERIOD_MS),
                         pdTRUE, // Auto-reload
                         NULL,   // Timer ID
                         btn_drv_debounce_timer_callback);

        if (NULL == debounce_timer)
        {
            return BTN_DRV_ERROR;
        }

        if (xTimerStart(debounce_timer, 0) != pdPASS)
        {
            xTimerDelete(debounce_timer, 0);
            debounce_timer = NULL;
            return BTN_DRV_ERROR;
        }
    }

    return BTN_DRV_OK;
}

/**
 * @brief Stop and delete timer when last button closed.
 */
static void btn_drv_deinit_debounce_timer(void)
{
    if (NULL != debounce_timer && 0 == button_count)
    {
        xTimerStop(debounce_timer, 0);
        xTimerDelete(debounce_timer, 0);
        debounce_timer = NULL;
    }
}

/**
 * @brief Read GPIO and apply active_low logic.
 * @param[in] dev Button driver instance
 * @return true if button is physically pressed, false otherwise
 */
static bool btn_drv_raw_key_pressed(const btn_drv_t* dev)
{
    if (false == dev->initialized)
    {
        return false;
    }

    int pin_level = gpio_get_level(dev->gpio_pin);

    /* Apply active_low logic */
    return dev->active_low ? (0 == pin_level) : (1 == pin_level);
}

/**
 * @brief Update button state using shift register debouncing.
 * @param[in,out] dev Button driver instance
 */
static void btn_drv_update_single_debounce(btn_drv_t* dev)
{
    if (false == dev->initialized)
    {
        return;
    }

    /* Shift register debouncing algorithm */
    /* Excerpt from https://www.ganssle.com/debouncing-pt2.htm, modified to fit
    my scenario: As long as the switch isn't closed ones shift through the
    state. When the user pushes on the button the stream changes to a bouncy
    pattern of ones and zeroes, but at some point there's the last bounce (a
    one) followed by a stream of zeroes. We OR in 0xFFFF <<
    (BTN_DRV_DEBOUNCE_SAMPLES + 1) to create a "don't care" condition (ones) in
    the upper bits. But as the button remains depressed the state continues to
    propagate zeroes. There's just the one time, when the last bouncy "one" was
    in the upper bit position, that the code returns a TRUE. That bit of
    wizardry eliminates bounces and detects the edge, the transition from open
    to closed. */
    dev->debounce_state_pressed = (dev->debounce_state_pressed << 1) |
                                  !btn_drv_raw_key_pressed(dev) |
                                  0xFFFFu << (BTN_DRV_DEBOUNCE_SAMPLES + 1);
    // Same goes for releasing but with inverted logic from closed to open:
    dev->debounce_state_released = (dev->debounce_state_released << 1) |
                                   btn_drv_raw_key_pressed(dev) |
                                   0xFFFFu << (BTN_DRV_DEBOUNCE_SAMPLES + 1);

    /* Button is considered pressed when we have DEBOUNCE_SAMPLES consecutive
     * readings */
    if (dev->debounce_state_pressed ==
        (uint16_t)(0xFFFFu << BTN_DRV_DEBOUNCE_SAMPLES))
    {
        dev->current_state = true;
    }
    else if (dev->debounce_state_released ==
             (uint16_t)(0xFFFFu << BTN_DRV_DEBOUNCE_SAMPLES))
    {
        dev->current_state = false;
    }
    // else: Keep previous state.
}

/**
 * @brief Validate ESP32 GPIO pin (excludes strapping pins).
 * @param[in] pin GPIO pin number to validate
 * @return true if pin is valid for button use, false otherwise
 */
static bool btn_drv_is_valid_gpio_pin(int pin)
{
    /* ESP32 valid GPIO pins (excluding strapping pins for safety) */
    if (pin < BTN_DRV_GPIO_MIN || pin > BTN_DRV_GPIO_MAX)
    {
        return false;
    }

    /* Check if pin is excluded */
    for (int i = 0; i < excluded_pins_count; i++)
    {
        if (pin == excluded_pins[i])
        {
            return false;
        }
    }

    /* GPIO 34-39 are input-only, but valid for buttons */
    return true;
}

/**
 * @brief Create mutex for thread-safe operation.
 * @return BTN_DRV_OK on success, BTN_DRV_ERROR on failure
 */
static int btn_drv_init_mutex(void)
{
    if (NULL == btn_mutex)
    {
        btn_mutex = xSemaphoreCreateMutex();
        if (NULL == btn_mutex)
        {
            return BTN_DRV_ERROR;
        }
    }
    return BTN_DRV_OK;
}

/**
 * @brief Delete mutex when no longer needed.
 */
static void btn_drv_deinit_mutex(void)
{
    if (NULL != btn_mutex)
    {
        vSemaphoreDelete(btn_mutex);
        btn_mutex = NULL;
    }
}
