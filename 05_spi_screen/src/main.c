/*
 * SSD1306 Hello World - Zephyr CFB
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/display/cfb.h>
#include <stdio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(display_app, LOG_LEVEL_INF);

int main(void)
{
	const struct device *dev;
	uint16_t rows;
	uint8_t ppt;
	uint8_t font_width;
	uint8_t font_height;

	LOG_INF("Starting Display App...");

	/* 1. 获取显示设备 */
	dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

	if (!device_is_ready(dev)) {
		LOG_ERR("Device not ready! Check overlay and wiring.");
		return 0;
	}

	/* 2. 开启显示 */
	display_blanking_off(dev);

	/* 3. 初始化 CFB */
	if (cfb_framebuffer_init(dev)) {
		LOG_ERR("CFB init failed!");
		return 0;
	}

	/* 4. 配置字体 */
	// 索引0通常是默认字体
	cfb_framebuffer_set_font(dev, 0);
	cfb_get_font_size(dev, 0, &font_width, &font_height);
	
	rows = cfb_get_display_parameter(dev, CFB_DISPLAY_ROWS);
	ppt = cfb_get_display_parameter(dev, CFB_DISPLAY_PPT);

	LOG_INF("Display Config: %dx%d px, Font: %dx%d", 
		cfb_get_display_parameter(dev, CFB_DISPLAY_WIDTH),
		cfb_get_display_parameter(dev, CFB_DISPLAY_HEIGHT),
		font_width, font_height);

	/* 5. 主循环：显示内容 */
	int count = 0;
	char buf[32];

	while (1) {
		// A. 清除缓冲区
		cfb_framebuffer_clear(dev, false);

		// B. 绘制文字
		cfb_print(dev, "Hello World!", 0, 0);
		
		cfb_print(dev, "Zephyr 4.3", 0, font_height);
		
		snprintf(buf, sizeof(buf), "Counter: %d", count++);
		cfb_print(dev, buf, 0, font_height * 2);

		// C. 绘制图形 (画个框)
		struct cfb_position start = {0, 0};
		struct cfb_position end = {127, 63};
		cfb_draw_rect(dev, &start, &end);

		// D. 提交到屏幕 (最关键一步)
		cfb_framebuffer_finalize(dev);

		// E. 闪烁 LED 或日志提示
		LOG_INF("Frame %d updated", count);
		printf("Frame %d updated", count);
		k_sleep(K_MSEC(500));
	}
	return 0;
}