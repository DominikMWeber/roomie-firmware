/* ###### Includes ###### */
#include "sd_drv.h"

/* ###### Private defines ###### */

/* ###### Private functions ###### */

/* ###### Private variables ###### */
static bool sd_drv_initialized = false;

/* ###### Public function implementation ###### */
int sd_drv_open(sd_drv_t *dev, const sd_drv_config_t *cfg)
{
    if (!dev || !cfg)
    {
        return SD_DRV_ERROR;
    }

    dev->cs_pin = cfg->cs_pin;

    if (!sd_drv_initialized)
    {
        if (!SD.begin(dev->cs_pin)) // Use default VSPI bus with default pins
        {
            return SD_DRV_ERROR;
        }

        sd_drv_initialized = true;
    }

    return SD_DRV_OK;
}

int sd_drv_open_file(sd_drv_t *dev, const char *path)
{
    if (!dev || !path)
    {
        return SD_DRV_ERROR;
    }

    dev->file = SD.open(path);

    if (!dev->file)
    {
        return SD_DRV_ERROR;
    }

    return SD_DRV_OK;
}

int sd_drv_read(sd_drv_t *dev, uint8_t *buffer, size_t len)
{
    if (!dev || !buffer || !dev->file)
    {
        return SD_DRV_ERROR;
    }

    if (!dev->file.available())
    {
        return 0; // EOF
    }

    return dev->file.read(buffer, len);
}

int sd_drv_seek(sd_drv_t *dev, size_t pos)
{
    if (!dev || !dev->file)
    {
        return SD_DRV_ERROR;
    }

    if (!dev->file.seek(pos)) // Arduino File::seek
    {
        return SD_DRV_ERROR;
    }

    return SD_DRV_OK;
}

void sd_drv_close_file(sd_drv_t *dev)
{
    if (dev && dev->file)
    {
        dev->file.close();
    }
}

void sd_drv_close(sd_drv_t *dev)
{
    /* TODO: For later use with ESP32 IDF */
}

/* ###### Private functions implementation ###### */
