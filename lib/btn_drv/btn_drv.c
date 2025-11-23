// TODO: Use FreeRTOS tick interrupt for debouncing when porting to ESP32 IDF

/* ###### Includes ###### */
#include "btn_drv.h"
#include <stdint.h>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include "freertos/semphr.h"

/* ###### Private defines ###### */
#define MAX_BUTTONS 8
#define DEBOUNCE_SAMPLES (BTN_DRV_DEBOUNCE_TIME_MS / BTN_DRV_TIMER_PERIOD_MS) // Calculated automatically

/* Debounce state constants */
#define BTN_DEBOUNCE_RELEASED 0xe000
#define BTN_DEBOUNCE_PRESSED 0xf000

/* ###### Private functions ###### */
static void debounce_timer_callback(TimerHandle_t xTimer);
static int init_debounce_timer(void);
static void deinit_debounce_timer(void);
static bool btn_raw_key_pressed(const btn_drv_t *dev);
static void btn_update_single_debounce(btn_drv_t *dev);
static bool is_valid_gpio_pin(int pin);
static int init_mutex(void);
static void deinit_mutex(void);

/* ###### Private variables ###### */
static btn_drv_t *button_instances[MAX_BUTTONS];
static uint8_t button_count = 0;
static TimerHandle_t debounce_timer = NULL;
static SemaphoreHandle_t btn_mutex = NULL;
static volatile bool debounce_update_needed = false;

/* ###### Public function implementation ###### */
int btn_drv_open(btn_drv_t *dev, const btn_drv_config_t *cfg)
{
    if (dev == NULL || cfg == NULL)
    {
        return BTN_DRV_ERROR;
    }

    // Validate GPIO pin
    if (!is_valid_gpio_pin(cfg->gpio_pin))
    {
        return BTN_DRV_ERROR;
    }

    // Initialize mutex on first use
    if (init_mutex() != BTN_DRV_OK)
    {
        return BTN_DRV_ERROR;
    }

    // Thread-safe section
    if (xSemaphoreTake(btn_mutex, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        return BTN_DRV_ERROR;
    }

    if (button_count >= MAX_BUTTONS)
    {
        xSemaphoreGive(btn_mutex);
        return BTN_DRV_ERROR;
    }

    // Initialize device structure
    dev->gpio_pin = cfg->gpio_pin;
    dev->active_low = cfg->active_low;
    dev->debounce_state = BTN_DEBOUNCE_RELEASED;
    dev->current_state = false;
    dev->is_initialized = false;

    // Configure GPIO
    gpio_config_t gpio_cfg = {
        .pin_bit_mask = (1ULL << cfg->gpio_pin),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = (cfg->pull_mode == BTN_DRV_INPUT_PULLUP) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = (cfg->pull_mode == BTN_DRV_INPUT_PULLDOWN) ? GPIO_PULLDOWN_ENABLE : GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE};

    if (gpio_config(&gpio_cfg) != ESP_OK)
    {
        xSemaphoreGive(btn_mutex);
        return BTN_DRV_ERROR;
    }

    // Initialize timer on first button
    if (button_count == 0)
    {
        int ret = init_debounce_timer();
        if (ret != BTN_DRV_OK)
        {
            gpio_reset_pin(cfg->gpio_pin);
            xSemaphoreGive(btn_mutex);
            return ret;
        }
    }

    // Add to button instances array
    button_instances[button_count] = dev;
    button_count++;
    dev->is_initialized = true;

    xSemaphoreGive(btn_mutex);
    return BTN_DRV_OK;
}

int btn_drv_close(btn_drv_t *dev)
{
    if (dev == NULL || !dev->is_initialized)
    {
        return BTN_DRV_ERROR;
    }

    // Thread-safe section
    if (xSemaphoreTake(btn_mutex, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        return BTN_DRV_ERROR;
    }

    // Remove from button instances array
    for (int i = 0; i < button_count; i++)
    {
        if (button_instances[i] == dev)
        {
            // Shift remaining buttons down
            for (int j = i; j < button_count - 1; j++)
            {
                button_instances[j] = button_instances[j + 1];
            }
            button_count--;
            break;
        }
    }

    // Reset GPIO to default state
    gpio_reset_pin(dev->gpio_pin);
    dev->is_initialized = false;

    // Deinitialize timer and mutex on last button
    if (button_count == 0)
    {
        deinit_debounce_timer();
        xSemaphoreGive(btn_mutex);
        deinit_mutex();
    }
    else
    {
        xSemaphoreGive(btn_mutex);
    }

    return BTN_DRV_OK;
}

bool btn_drv_is_pressed(const btn_drv_t *dev)
{
    if (dev == NULL || !dev->is_initialized)
    {
        return false;
    }

    return dev->current_state;
}

void btn_drv_update_debounce(void)
{
    // Check if update is needed (set by timer callback)
    if (!debounce_update_needed)
    {
        return;
    }

    debounce_update_needed = false;

    // Thread-safe debounce update
    if (btn_mutex != NULL && xSemaphoreTake(btn_mutex, 0) == pdTRUE)
    {
        for (int i = 0; i < button_count; i++)
        {
            if (button_instances[i] != NULL)
            {
                btn_update_single_debounce(button_instances[i]);
            }
        }
        xSemaphoreGive(btn_mutex);
    }
}

/* ###### Private functions implementation ###### */

/** @brief Timer callback - sets debounce update flag (ISR-safe) */
static void debounce_timer_callback(TimerHandle_t xTimer)
{
    // Set flag for deferred processing - ISR safe
    debounce_update_needed = true;
}

/** @brief Initialize 10ms debounce timer on first button */
static int init_debounce_timer(void)
{
    if (debounce_timer == NULL)
    {
        debounce_timer = xTimerCreate(
            "btn_debounce",
            pdMS_TO_TICKS(BTN_DRV_TIMER_PERIOD_MS),
            pdTRUE, // Auto-reload
            NULL,   // Timer ID
            debounce_timer_callback);

        if (debounce_timer == NULL)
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

/** @brief Stop and delete timer when last button closed */
static void deinit_debounce_timer(void)
{
    if (debounce_timer != NULL && button_count == 0)
    {
        xTimerStop(debounce_timer, 0);
        xTimerDelete(debounce_timer, 0);
        debounce_timer = NULL;
    }
}

/** @brief Read GPIO and apply active_low logic */
static bool btn_raw_key_pressed(const btn_drv_t *dev)
{
    if (!dev->is_initialized)
    {
        return false;
    }

    int pin_level = gpio_get_level(dev->gpio_pin);

    // Apply active_low logic
    return dev->active_low ? (pin_level == 0) : (pin_level == 1);
}

/** @brief Update button state using shift register debouncing */
static void btn_update_single_debounce(btn_drv_t *dev)
{
    if (!dev->is_initialized)
    {
        return;
    }

    // Shift register debouncing algorithm
    dev->debounce_state = (dev->debounce_state << 1) | btn_raw_key_pressed(dev) | BTN_DEBOUNCE_RELEASED;

    // Button is considered pressed when we have DEBOUNCE_SAMPLES consecutive pressed readings
    if (dev->debounce_state == BTN_DEBOUNCE_PRESSED)
    {
        dev->current_state = true;
    }
    // Button is considered released when we have DEBOUNCE_SAMPLES consecutive released readings
    else if (dev->debounce_state == BTN_DEBOUNCE_RELEASED)
    {
        dev->current_state = false;
    }
    // Else maintain current state (transitioning)
}

/** @brief Validate ESP32 GPIO pin (excludes strapping pins) */
static bool is_valid_gpio_pin(int pin)
{
    // ESP32 valid GPIO pins (excluding strapping pins for safety)
    // Strapping pins: 0, 2, 5, 12, 15 should be avoided for buttons
    if (pin < BTN_DRV_GPIO_MIN || pin > BTN_DRV_GPIO_MAX)
    {
        return false;
    }

    // Exclude strapping pins and input-only pins
    if (pin == 0 || pin == 2 || pin == 5 || pin == 12 || pin == 15)
    {
        return false;
    }

    // GPIO 34-39 are input-only, but valid for buttons
    return true;
}

/** @brief Create mutex for thread-safe operation */
static int init_mutex(void)
{
    if (btn_mutex == NULL)
    {
        btn_mutex = xSemaphoreCreateMutex();
        if (btn_mutex == NULL)
        {
            return BTN_DRV_ERROR;
        }
    }
    return BTN_DRV_OK;
}

/** @brief Delete mutex when no longer needed */
static void deinit_mutex(void)
{
    if (btn_mutex != NULL)
    {
        vSemaphoreDelete(btn_mutex);
        btn_mutex = NULL;
    }
}
