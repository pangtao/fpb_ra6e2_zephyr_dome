/*
 * SSD1306 + ADC (AN002/AN004) Example
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/adc.h>
#include <stdio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(adc_display, LOG_LEVEL_INF);

/* ================= ADC 配置 ================= */

/* 获取设备树中的 adc0 节点 */
const struct device *adc_dev = DEVICE_DT_GET(DT_NODELABEL(adc0));

/* 定义通道 ID (对应硬件 ANx) */
#define ADC_CHANNEL_ID_AN002  2
#define ADC_CHANNEL_ID_AN004  4

/* ADC 分辨率 */
#define ADC_RESOLUTION        12
/* 缓冲区大小 */
#define ADC_BUFFER_SIZE       2

static int16_t m_sample_buffer[ADC_BUFFER_SIZE];

/* 通用通道配置函数 */
static int setup_adc_channel(int channel_id)
{
	struct adc_channel_cfg channel_cfg = {
		.gain             = ADC_GAIN_1,
		.reference        = ADC_REF_INTERNAL,
		.acquisition_time = ADC_ACQ_TIME_DEFAULT,
		.channel_id       = channel_id,
	};

	int ret = adc_channel_setup(adc_dev, &channel_cfg);
	if (ret != 0) {
		LOG_ERR("Setting up ADC channel %d failed with code %d", channel_id, ret);
	}
	return ret;
}

/* 读取函数 */
static int read_adc(int channel_id, int16_t *result)
{
	int ret;
	
	/* 配置采样序列 */
	struct adc_sequence sequence = {
		.channels    = BIT(channel_id),
		.buffer      = result,
		/* 注意：buffer_size 必须足够大以容纳请求的样本 */
		.buffer_size = sizeof(int16_t), 
		.resolution  = ADC_RESOLUTION,
	};

	ret = adc_read(adc_dev, &sequence);
	if (ret != 0) {
		LOG_ERR("ADC read failed with code %d", ret);
	}

	return ret;
}

/* ================= 主函数 ================= */

int main(void)
{
	const struct device *display_dev;
	uint8_t font_width;
	uint8_t font_height;
	char buf[32];

	LOG_INF("Starting ADC & Display App...");

	/* ---------------- 1. 初始化 ADC ---------------- */
	if (!device_is_ready(adc_dev)) {
		LOG_ERR("ADC device not ready!");
		return 0;
	}

	/* 配置 AN002 */
	if (setup_adc_channel(ADC_CHANNEL_ID_AN002) != 0) {
		LOG_ERR("Failed to setup AN002");
		return 0;
	}
	
	/* 配置 AN004 */
	if (setup_adc_channel(ADC_CHANNEL_ID_AN004) != 0) {
		LOG_ERR("Failed to setup AN004");
		return 0;
	}

	/* ---------------- 2. 初始化 显示屏 ---------------- */
	display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

	if (!device_is_ready(display_dev)) {
		LOG_ERR("Display device not ready! Check overlay and wiring.");
		return 0;
	}

	display_blanking_off(display_dev);

	if (cfb_framebuffer_init(display_dev)) {
		LOG_ERR("CFB init failed!");
		return 0;
	}

	cfb_framebuffer_set_font(display_dev, 0);
	cfb_get_font_size(display_dev, 0, &font_width, &font_height);

	LOG_INF("System Initialized. Starting Loop.");

	/* ---------------- 3. 主循环 ---------------- */
	while (1) {
		int16_t val_an002 = 0;
		int16_t val_an004 = 0;

		// A. 读取 ADC 数据
		// 这里的 &m_sample_buffer[0] 只是临时存放读取结果
		if (read_adc(ADC_CHANNEL_ID_AN002, &m_sample_buffer[0]) == 0) {
			val_an002 = m_sample_buffer[0];
		}

		if (read_adc(ADC_CHANNEL_ID_AN004, &m_sample_buffer[0]) == 0) {
			val_an004 = m_sample_buffer[0];
		}

		// B. 串口打印
		LOG_INF("ADC Read -> AN002: %d, AN004: %d", val_an002, val_an004);
		// 或者使用 printf 直接输出原始格式
		// printf("AN002=%d, AN004=%d\n", val_an002, val_an004);


		// C. 屏幕显示
		cfb_framebuffer_clear(display_dev, false);

		// 显示标题
		cfb_print(display_dev, "ADC Monitor", 0, 0);

		// 显示 AN002 数据 (第2行)
		snprintf(buf, sizeof(buf), "AN002: %d", val_an002);
		cfb_print(display_dev, buf, 0, font_height + 2);

		// 显示 AN004 数据 (第3行)
		snprintf(buf, sizeof(buf), "AN004: %d", val_an004);
		cfb_print(display_dev, buf, 0, (font_height * 2) + 4);

		// 画一个简单的进度条来表示 AN002 的值 (假设最大值 4095)
		// 简单的映射：(val / 4095) * 128 (屏幕宽度)
		if (val_an002 > 0) {
			int bar_width = (val_an002 * 100) / 4095; // 限制一下宽度避免太长
			if (bar_width > 120) bar_width = 120;
			
			struct cfb_position start = {0, (font_height * 3) + 6};
			struct cfb_position end = {bar_width, (font_height * 3) + 10};
			cfb_draw_rect(display_dev, &start, &end);
		}

		// 刷新到屏幕
		cfb_framebuffer_finalize(display_dev);

		// D. 延时
		k_sleep(K_MSEC(500));
	}
	return 0;
}