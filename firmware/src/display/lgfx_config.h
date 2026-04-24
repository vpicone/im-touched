#pragma once

// LovyanGFX config for ES3C28P / ES3N28P (ILI9341V 2.8" IPS, 240x320).
// Pin assignments from datasheet §4.2 (ES3C28P_ES2N28P_Specification_V1.0.pdf).
//
//   CS   = GPIO10     DC   = GPIO46     SCLK = GPIO12
//   MOSI = GPIO11     MISO = GPIO13     BL   = GPIO45 (high = on)
//   RST  = shared with CHIP_PU (main chip reset); not separately driven.

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ILI9341 _panel;
    lgfx::Bus_SPI       _bus;
    lgfx::Light_PWM     _light;

public:
    LGFX() {
        {   // SPI bus. GPIO 10/11/12/13 are ESP32-S3 FSPI IOMUX pins, which
            // allow direct (non-GPIO-matrix) routing up to 80 MHz.
            auto cfg = _bus.config();
            cfg.spi_host    = SPI2_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = 60000000;   // benched 2026-04-24: 80 MHz tears occasionally; 60 MHz stable
            cfg.freq_read   = 16000000;
            cfg.spi_3wire   = false;
            cfg.use_lock    = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk    = 12;
            cfg.pin_mosi    = 11;
            cfg.pin_miso    = 13;
            cfg.pin_dc      = 46;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {   // Panel.
            auto cfg = _panel.config();
            cfg.pin_cs          = 10;
            cfg.pin_rst         = -1;   // shared with CHIP_PU
            cfg.pin_busy        = -1;
            cfg.panel_width     = 240;
            cfg.panel_height    = 320;
            cfg.offset_x        = 0;
            cfg.offset_y        = 0;
            cfg.offset_rotation = 0;
            cfg.dummy_read_pixel = 8;
            cfg.dummy_read_bits  = 1;
            cfg.readable        = false;
            cfg.invert          = true;   // IPS variants typically need inversion;
                                          // verify in §7 step 1 (flip if whites look black).
            cfg.rgb_order       = false;  // flip if red/blue appear swapped.
            cfg.dlen_16bit      = false;
            cfg.bus_shared      = false;
            _panel.config(cfg);
        }
        {   // Backlight (PWM). Datasheet §4.2: high = on.
            auto cfg = _light.config();
            cfg.pin_bl      = 45;
            cfg.invert      = false;
            cfg.freq        = 20000;
            cfg.pwm_channel = 7;
            _light.config(cfg);
            _panel.setLight(&_light);
        }
        setPanel(&_panel);
    }
};
