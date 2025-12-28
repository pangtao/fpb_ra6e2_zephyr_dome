#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/dac.h> 
#include <stdio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(dac_loopback_test, LOG_LEVEL_INF);

/* ---------------- 硬件配置 ---------------- */

/* ADC 配置: AN011 对应 P013 */
const struct device *adc_dev = DEVICE_DT_GET(DT_NODELABEL(adc0));
#define ADC_CHANNEL_ID_AN011  11
#define ADC_RESOLUTION        12

/* DAC 配置: DA0 对应 P014 */
const struct device *dac_dev = DEVICE_DT_GET(DT_NODELABEL(dac0));
#define DAC_CHANNEL_ID        0
#define DAC_RESOLUTION        12

/* ---------------- 辅助函数 ---------------- */

static int setup_adc(void)
{
	struct adc_channel_cfg channel_cfg = {
		.gain             = ADC_GAIN_1,
		.reference        = ADC_REF_INTERNAL,
		.acquisition_time = ADC_ACQ_TIME_DEFAULT,
		.channel_id       = ADC_CHANNEL_ID_AN011,
	};
	return adc_channel_setup(adc_dev, &channel_cfg);
}

static int setup_dac(void)
{
	struct dac_channel_cfg dac_cfg = {
		.channel_id = DAC_CHANNEL_ID,
		.resolution = DAC_RESOLUTION,
	};
	return dac_channel_setup(dac_dev, &dac_cfg);
}

static int read_adc_an011(int16_t *val)
{
	struct adc_sequence sequence = {
		.channels    = BIT(ADC_CHANNEL_ID_AN011),
		.buffer      = val,
		.buffer_size = sizeof(int16_t),
		.resolution  = ADC_RESOLUTION,
	};
	return adc_read(adc_dev, &sequence);
}

static int write_dac_da0(uint32_t val)
{
	if (val > 4095) val = 4095;
	/* Zephyr 4.x 新版 API: 直接写入数值 */
	return dac_write_value(dac_dev, DAC_CHANNEL_ID, val);
}

/* ---------------- 主函数 ---------------- */

int main(void)
{
	const struct device *display_dev;
	uint8_t font_width, font_height;
	char buf[64];
	
	/* 变量定义 */
	int16_t adc_read_val = 0;   // ADC 读到的值
	int32_t dac_set_val = 0;    // 计划输出的 DAC 值
	int step = 100;             // 每次增加的步长
	int direction = 1;          // 1: 增加, 0: 减少

	LOG_INF("Starting DAC Output -> ADC Measure Loop...");

	/* 1. 初始化外设 */
	if (!device_is_ready(adc_dev) || !device_is_ready(dac_dev)) {
		LOG_ERR("ADC or DAC device not ready");
		return 0;
	}

	display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	if (!device_is_ready(display_dev)) {
		LOG_ERR("Display device not ready");
		return 0;
	}

	setup_adc();
	setup_dac();

	cfb_framebuffer_init(display_dev);
	display_blanking_off(display_dev);
	cfb_framebuffer_set_font(display_dev, 0);
	cfb_get_font_size(display_dev, 0, &font_width, &font_height);

	/* 2. 主循环 */
	while (1) {
		/* --- Step A: 生成波形 (三角波) --- */
		if (direction) {
			dac_set_val += step;
			if (dac_set_val >= 4000) direction = 0; // 上限
		} else {
			dac_set_val -= step;
			if (dac_set_val <= 100) direction = 1;  // 下限
		}

		/* --- Step B: DAC 输出电压 --- */
		write_dac_da0((uint32_t)dac_set_val);

		/* 稍微延时等待电压稳定 (可选) */
		k_busy_wait(1000); // 1ms

		/* --- Step C: ADC 读取电压 --- */
		read_adc_an011(&adc_read_val);
		if (adc_read_val < 0) adc_read_val = 0;

		/* 计算误差 */
		int diff = adc_read_val - dac_set_val;

		/* --- Step D: 串口日志 --- */
		LOG_INF("DAC Set: %d | ADC Read: %d | Diff: %d", dac_set_val, adc_read_val, diff);

		/* --- Step E: 屏幕显示 --- */
		cfb_framebuffer_clear(display_dev, false);

		// 标题
		cfb_print(display_dev, "DAC Out -> ADC In", 0, 0);

		// 显示 DAC 设定值
		snprintf(buf, sizeof(buf), "DAC: %d", dac_set_val);
		cfb_print(display_dev, buf, 0, font_height + 2);

		// 显示 ADC 读取值
		snprintf(buf, sizeof(buf), "ADC: %d", adc_read_val);
		cfb_print(display_dev, buf, 0, (font_height * 2) + 4);

		// 绘制双进度条对比
		// 上条: DAC (空心框)
		int dac_w = (dac_set_val * 100) / 4095;
		struct cfb_position d_start = {0, (font_height * 3) + 8};
		struct cfb_position d_end = {dac_w, (font_height * 3) + 12};
		// 下条: ADC (实心框)
		int adc_w = (adc_read_val * 100) / 4095;
		struct cfb_position a_start = {0, (font_height * 3) + 14};
		struct cfb_position a_end = {adc_w, (font_height * 3) + 18};
		
		cfb_draw_rect(display_dev, &d_start, &d_end); // 画框
		cfb_draw_rect(display_dev, &a_start, &a_end); // 画框


		cfb_framebuffer_finalize(display_dev);

		/* 延时控制波形速度 */
		k_sleep(K_MSEC(10));
	}
	return 0;
}