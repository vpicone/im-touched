#include "battery.h"

#include <atomic>
#include <driver/usb_serial_jtag.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Datasheet §4.2: GPIO9 = battery voltage ADC sense (= ADC1 channel 8 on S3).
// The ES3C28P has an on-board resistor divider between VBAT and GPIO9 so the
// ~4 V battery fits within the ADC's range; assume 1:1 (mV reading = battery
// mV / 2) until calibrated against a multimeter.
static constexpr adc_unit_t      ADC_UNIT_BATT = ADC_UNIT_1;
static constexpr adc_channel_t   ADC_CHAN_BATT = ADC_CHANNEL_8;
static constexpr float           DIVIDER       = 2.0f;
static constexpr uint32_t        SAMPLE_MS     = 250;
static constexpr int             SAMPLES_AVG   = 8;
// Resting LiPo sits 4.10–4.15 V when full and below 4.05 V quickly thereafter,
// so anything ≥ 4.08 V is a reliable "near-full / on-charger" signal.  Trade-
// off: badge will linger for a few minutes after unplugging a full battery.
static constexpr uint32_t        EXT_POWER_MV  = 4080;

static const char* TAG = "batt";

// Trend-based "charging" detection — for dumb-brick chargers where the USB
// host isn't enumerated.  Sample the smoothed voltage every TREND_INTERVAL_MS
// for TREND_SAMPLES samples (= 60 s window) and call it charging if the
// voltage has climbed by more than TREND_RISE_MV over that window.
static constexpr uint32_t TREND_INTERVAL_MS = 5000;
static constexpr int      TREND_SAMPLES     = 12;
static constexpr uint32_t TREND_RISE_MV     = 4;     // ~0.07 mV/s, well under CC slope

static adc_oneshot_unit_handle_t s_adc  = nullptr;
static adc_cali_handle_t         s_cali = nullptr;
static std::atomic<uint32_t>     s_voltage_mv{0};
static std::atomic<bool>         s_ext_power{false};
static std::atomic<bool>         s_charging{false};

static void init_adc() {
    adc_oneshot_unit_init_cfg_t unit_cfg = {};
    unit_cfg.unit_id = ADC_UNIT_BATT;
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &s_adc));

    adc_oneshot_chan_cfg_t ch_cfg = {};
    ch_cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    ch_cfg.atten    = ADC_ATTEN_DB_12;        // 0..~3.1 V at the pad
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, ADC_CHAN_BATT, &ch_cfg));

    adc_cali_curve_fitting_config_t cali_cfg = {};
    cali_cfg.unit_id  = ADC_UNIT_BATT;
    cali_cfg.atten    = ADC_ATTEN_DB_12;
    cali_cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (adc_cali_create_scheme_curve_fitting(&cali_cfg, &s_cali) != ESP_OK) {
        ESP_LOGW(TAG, "calibration scheme unavailable; readings will be raw");
        s_cali = nullptr;
    }
}

static uint8_t mv_to_percent(uint32_t mv) {
    // Very rough piecewise LiPo curve.  Good enough for an on-screen badge.
    if (mv >= 4100) return 100;
    if (mv >= 3950) return 80 + (mv - 3950) * 20 / 150;
    if (mv >= 3800) return 50 + (mv - 3800) * 30 / 150;
    if (mv >= 3700) return 25 + (mv - 3700) * 25 / 100;
    if (mv >= 3500) return  5 + (mv - 3500) * 20 / 200;
    if (mv >= 3300) return      (mv - 3300) *  5 / 200;
    return 0;
}

static void task(void*) {
    uint32_t ring[SAMPLES_AVG] = {0};
    int      idx = 0;
    bool     warm = false;
    for (;;) {
        int raw = 0;
        if (adc_oneshot_read(s_adc, ADC_CHAN_BATT, &raw) != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(SAMPLE_MS));
            continue;
        }
        int pad_mv = raw;
        if (s_cali) adc_cali_raw_to_voltage(s_cali, raw, &pad_mv);
        const uint32_t batt_mv = (uint32_t)(pad_mv * DIVIDER);

        ring[idx] = batt_mv;
        idx = (idx + 1) % SAMPLES_AVG;
        if (idx == 0) warm = true;

        uint32_t sum = 0;
        const int n = warm ? SAMPLES_AVG : (idx == 0 ? SAMPLES_AVG : idx);
        for (int i = 0; i < n; ++i) sum += ring[i];
        const uint32_t avg_mv = sum / n;

        s_voltage_mv.store(avg_mv);
        s_ext_power.store(avg_mv >= EXT_POWER_MV);

        // Voltage-trend sampling — runs every TREND_INTERVAL_MS regardless of
        // the faster ADC loop above.
        static uint32_t trend_ring[TREND_SAMPLES] = {0};
        static int      trend_idx  = 0;
        static bool     trend_warm = false;
        static int64_t  trend_last = 0;
        const int64_t   now_us     = esp_timer_get_time();
        if (now_us - trend_last >= (int64_t)TREND_INTERVAL_MS * 1000) {
            trend_last = now_us;
            const uint32_t oldest = trend_ring[trend_idx];  // about-to-overwrite slot
            trend_ring[trend_idx] = avg_mv;
            trend_idx = (trend_idx + 1) % TREND_SAMPLES;
            if (trend_idx == 0) trend_warm = true;
            if (trend_warm) {
                // A 4 mV rise over the full 60 s window flags as charging.
                s_charging.store(avg_mv > oldest + TREND_RISE_MV);
            }
        }

        static int log_div = 0;
        if (++log_div >= (2000 / SAMPLE_MS)) {  // ~every 2s
            log_div = 0;
            ESP_LOGI(TAG, "batt_mv=%u ext=%d charging=%d",
                     (unsigned)avg_mv, (int)s_ext_power.load(),
                     (int)s_charging.load());
        }

        vTaskDelay(pdMS_TO_TICKS(SAMPLE_MS));
    }
}

namespace battery {

void start() {
    init_adc();
    xTaskCreatePinnedToCore(task, "batt", 4096, nullptr, 2, nullptr, 0);
}

uint32_t voltage_mv()        { return s_voltage_mv.load(); }
uint8_t  percent()           { return mv_to_percent(s_voltage_mv.load()); }
bool on_external_power() {
    // PC host enumerated — instant truth (SOF packets arriving).
    if (usb_serial_jtag_is_connected()) return true;
    // Otherwise look for a sustained upward voltage trend (~60 s window).
    // We deliberately don't use a static voltage threshold: a freshly-
    // unplugged full battery rests at 4.10–4.15 V for hours, which would
    // pin the badge "on" long after USB is gone.
    return s_charging.load();
}

}  // namespace battery
