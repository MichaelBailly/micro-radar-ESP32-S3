#pragma once

#include <LovyanGFX.hpp>
// The RGB bus/panel for ESP32-S3 is not pulled in by LovyanGFX.hpp itself
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <lgfx/v1/touch/Touch_GT911.hpp>

// Waveshare ESP32-S3-Touch-LCD-2.8C
// ST7701 480x480 round IPS panel, driven by the ESP32-S3 RGB (LCD_CAM)
// peripheral with a 3-wire SPI command interface. LCD reset, LCD chip-select
// and touch reset live on a TCA9554PWR I2C expander (0x20), so init() must
// drive those bits around the LovyanGFX bring-up.
// Capacitive touch is a GT911 on the shared I2C bus (SDA=15, SCL=7, INT=16).
// Pin map, timings and init commands are from Waveshare's Arduino demo.

namespace ws28c
{
    constexpr uint8_t TCA9554_ADDR   = 0x20;
    constexpr uint8_t GT911_ADDR     = 0x5D;
    constexpr uint8_t REG_OUTPUT     = 0x01;
    constexpr uint8_t REG_CONFIG     = 0x03;
    constexpr uint8_t BIT_LCD_RST    = 0x01;  // EXIO1
    constexpr uint8_t BIT_TP_RST     = 0x02;  // EXIO2
    constexpr uint8_t BIT_LCD_CS     = 0x04;  // EXIO3

    constexpr int DISPLAY_SIZE  = 480;
    constexpr int I2C_PORT      = 0;
    constexpr int PIN_I2C_SDA   = 15;
    constexpr int PIN_I2C_SCL   = 7;
    constexpr int PIN_TP_INT    = 16;
    constexpr int PIN_BACKLIGHT = 6;
    constexpr uint32_t I2C_FREQ = 400000;

    inline void expanderWrite(uint8_t reg, uint8_t value)
    {
        const uint8_t buf[2] = { reg, value };
        lgfx::i2c::transactionWrite(I2C_PORT, TCA9554_ADDR, buf, sizeof(buf), I2C_FREQ);
    }

    inline void expanderOutput(uint8_t value)
    {
        expanderWrite(REG_OUTPUT, value);
    }
}

// Vendor init list (Waveshare Display_ST7701.cpp), re-encoded as a LovyanGFX
// command_list: cmd, len, params... ; 0xFF,0xFF terminates; CMD_INIT_DELAY
// (0x80) OR'd into len adds one trailing millisecond byte.
class Panel_ST7701_WS28C : public lgfx::Panel_ST7701_Base
{
protected:
    const uint8_t* getInitCommands(uint8_t listno) const override
    {
        static constexpr const uint8_t list0[] = {
            0xFF,  5, 0x77, 0x01, 0x00, 0x00, 0x13,
            0xEF,  1, 0x08,

            // Command2 BK0
            0xFF,  5, 0x77, 0x01, 0x00, 0x00, 0x10,
            0xC0,  2, 0x3B, 0x00,
            0xC1,  2, 0x10, 0x0C,
            0xC2,  2, 0x07, 0x0A,
            0xC7,  1, 0x00,
            0xCC,  1, 0x10,
            0xCD,  1, 0x08,
            // Positive / negative gamma
            0xB0, 16, 0x05, 0x12, 0x98, 0x0E, 0x0F, 0x07, 0x07, 0x09,
                        0x09, 0x23, 0x05, 0x52, 0x0F, 0x67, 0x2C, 0x11,
            0xB1, 16, 0x0B, 0x11, 0x97, 0x0C, 0x12, 0x06, 0x06, 0x08,
                        0x08, 0x22, 0x03, 0x51, 0x11, 0x66, 0x2B, 0x0F,

            // Command2 BK1 - power / VCOM
            0xFF,  5, 0x77, 0x01, 0x00, 0x00, 0x11,
            0xB0,  1, 0x5D,
            0xB1,  1, 0x3E,
            0xB2,  1, 0x81,
            0xB3,  1, 0x80,
            0xB5,  1, 0x4E,
            0xB7,  1, 0x85,
            0xB8,  1, 0x20,
            0xC1,  1, 0x78,
            0xC2,  1, 0x78,
            0xD0,  1, 0x88,
            // Gate / source timing
            0xE0,  3, 0x00, 0x00, 0x02,
            0xE1, 11, 0x06, 0x30, 0x08, 0x30, 0x05, 0x30, 0x07, 0x30,
                        0x00, 0x33, 0x33,
            0xE2, 12, 0x11, 0x11, 0x33, 0x33, 0xF4, 0x00, 0x00, 0x00,
                        0xF4, 0x00, 0x00, 0x00,
            0xE3,  4, 0x00, 0x00, 0x11, 0x11,
            0xE4,  2, 0x44, 0x44,
            0xE5, 16, 0x0D, 0xF5, 0x30, 0xF0, 0x0F, 0xF7, 0x30, 0xF0,
                        0x09, 0xF1, 0x30, 0xF0, 0x0B, 0xF3, 0x30, 0xF0,
            0xE6,  4, 0x00, 0x00, 0x11, 0x11,
            0xE7,  2, 0x44, 0x44,
            0xE8, 16, 0x0C, 0xF4, 0x30, 0xF0, 0x0E, 0xF6, 0x30, 0xF0,
                        0x08, 0xF0, 0x30, 0xF0, 0x0A, 0xF2, 0x30, 0xF0,
            0xE9,  2, 0x36, 0x01,
            0xEB,  7, 0x00, 0x01, 0xE4, 0xE4, 0x44, 0x88, 0x40,
            0xED, 16, 0xFF, 0x10, 0xAF, 0x76, 0x54, 0x2B, 0xCF, 0xFF,
                        0xFF, 0xFC, 0xB2, 0x45, 0x67, 0xFA, 0x01, 0xFF,
            0xEF,  6, 0x08, 0x08, 0x08, 0x45, 0x3F, 0x54,

            // Back to user command set
            0xFF,  5, 0x77, 0x01, 0x00, 0x00, 0x00,
            0x11, CMD_INIT_DELAY, 120,         // Sleep Out
            0x3A,  1, 0x66,                    // RGB666
            0x36,  1, 0x00,
            0x35,  1, 0x00,
            0x29,  0,                          // Display On
            0xFF, 0xFF,
        };
        switch (listno) {
            case 0:  return list0;
            default: return nullptr;
        }
    }
};

class LGFX : public lgfx::LGFX_Device
{
    Panel_ST7701_WS28C _panel;
    lgfx::Bus_RGB _bus;
    lgfx::Touch_GT911 _touch;

public:
    LGFX(void)
    {
        {
            auto cfg = _panel.config();
            cfg.memory_width  = ws28c::DISPLAY_SIZE;
            cfg.memory_height = ws28c::DISPLAY_SIZE;
            cfg.panel_width   = ws28c::DISPLAY_SIZE;
            cfg.panel_height  = ws28c::DISPLAY_SIZE;
            cfg.offset_x      = 0;
            cfg.offset_y      = 0;
            cfg.invert        = false;  // vendor list never sends 0x21
            cfg.pin_rst       = -1;     // reset is a TCA9554 expander bit
            _panel.config(cfg);
        }
        {
            // 3-wire SPI command interface. CS is an expander bit, so
            // LovyanGFX is told there is none and init() owns the CS window.
            auto detail = _panel.config_detail();
            detail.pin_cs    = -1;
            detail.pin_sclk  = 2;
            detail.pin_mosi  = 1;
            detail.use_psram = 1;
            _panel.config_detail(detail);
        }
        {
            auto cfg = _bus.config();
            cfg.panel = &_panel;

            cfg.pin_hsync   = 38;
            cfg.pin_vsync   = 39;
            cfg.pin_henable = 40;   // DE
            cfg.pin_pclk    = 41;

            cfg.pin_d0  =  5;
            cfg.pin_d1  = 45;
            cfg.pin_d2  = 48;
            cfg.pin_d3  = 47;
            cfg.pin_d4  = 21;
            cfg.pin_d5  = 14;
            cfg.pin_d6  = 13;
            cfg.pin_d7  = 12;
            cfg.pin_d8  = 11;
            cfg.pin_d9  = 10;
            cfg.pin_d10 =  9;
            cfg.pin_d11 = 46;
            cfg.pin_d12 =  3;
            cfg.pin_d13 =  8;
            cfg.pin_d14 = 18;
            cfg.pin_d15 = 17;

            // 12 MHz pixel clock: direct-from-PSRAM DMA keeps up without drift.
            cfg.freq_write = 12000000;

            // Vendor timings (Display_ST7701.h).
            cfg.hsync_pulse_width = 8;
            cfg.hsync_back_porch  = 10;
            cfg.hsync_front_porch = 50;
            cfg.vsync_pulse_width = 2;
            cfg.vsync_back_porch  = 18;
            cfg.vsync_front_porch = 8;
            cfg.pclk_active_neg   = 0;
            cfg.hsync_polarity    = 0;
            cfg.vsync_polarity    = 0;
            cfg.de_idle_high      = 1;
            cfg.pclk_idle_high    = 0;

            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _touch.config();
            cfg.x_min           = 0;
            cfg.x_max           = ws28c::DISPLAY_SIZE - 1;
            cfg.y_min           = 0;
            cfg.y_max           = ws28c::DISPLAY_SIZE - 1;
            cfg.pin_int         = -1; // Poll over I2C to avoid INT polarity mismatch
            cfg.pin_rst         = -1; // Reset is driven via TCA9554 EXIO2 in init()
            cfg.bus_shared      = false;
            cfg.offset_rotation = 0;
            cfg.i2c_port        = ws28c::I2C_PORT;
            cfg.i2c_addr        = ws28c::GT911_ADDR;
            cfg.pin_sda         = ws28c::PIN_I2C_SDA;
            cfg.pin_scl         = ws28c::PIN_I2C_SCL;
            cfg.freq            = ws28c::I2C_FREQ;
            _touch.config(cfg);
            _panel.setTouch(&_touch);
        }
        setPanel(&_panel);
    }

    bool init()
    {
        using namespace ws28c;

        // Shared I2C bus (expander, GT911 touch, IMU, RTC) and backlight
        lgfx::i2c::init(I2C_PORT, PIN_I2C_SDA, PIN_I2C_SCL);
        pinMode(PIN_BACKLIGHT, OUTPUT);
        digitalWrite(PIN_BACKLIGHT, HIGH);

        // Hold GT911 INT low during reset so it latches I2C address 0x5D
        pinMode(PIN_TP_INT, OUTPUT);
        digitalWrite(PIN_TP_INT, LOW);

        // All expander pins as outputs
        expanderWrite(REG_CONFIG, 0x00);

        // Pulse LCD and touch resets together
        expanderOutput(BIT_TP_RST | BIT_LCD_RST | BIT_LCD_CS);
        delay(10);
        expanderOutput(BIT_LCD_CS);
        delay(20);
        expanderOutput(BIT_TP_RST | BIT_LCD_RST | BIT_LCD_CS);
        delay(120);

        // Release GT911 INT to input now that its I2C address is latched
        pinMode(PIN_TP_INT, INPUT);

        // Hold CS low across the whole 3-wire SPI init sequence
        expanderOutput(BIT_TP_RST | BIT_LCD_RST);
        delay(10);
        const bool ok = lgfx::LGFX_Device::init();
        expanderOutput(BIT_TP_RST | BIT_LCD_RST | BIT_LCD_CS);

        return ok;
    }
};
