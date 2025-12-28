#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/display/cfb.h>
#include <stdio.h>

int main(void)
{
	const struct device *dev_disp;
	const struct device *dev_sensor;
	
	uint8_t font_height;
	uint8_t font_width;
	char buf[32];

	/* 1. 初始化屏幕 */
	dev_disp = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	if (!device_is_ready(dev_disp)) {
		return 0;
	}

	display_blanking_off(dev_disp);
	if (cfb_framebuffer_init(dev_disp)) {
		return 0;
	}
	
	cfb_framebuffer_set_font(dev_disp, 0);
	cfb_get_font_size(dev_disp, 0, &font_width, &font_height);

	/* 2. 获取 AHT20 传感器 (对应 Overlay 中的 aht20 标签) */
	dev_sensor = DEVICE_DT_GET(DT_NODELABEL(aht20));

	while (1) {
		struct sensor_value temp, humidity;
		bool sensor_ok = false;

		/* 读取数据 */
		if (device_is_ready(dev_sensor)) {
			// AHT20 获取流程
			int ret = sensor_sample_fetch(dev_sensor);
			if (ret == 0) {
				sensor_channel_get(dev_sensor, SENSOR_CHAN_AMBIENT_TEMP, &temp);
				sensor_channel_get(dev_sensor, SENSOR_CHAN_HUMIDITY, &humidity);
				sensor_ok = true;
			}
		}

		/* 绘图 */
		cfb_framebuffer_clear(dev_disp, false);
		cfb_print(dev_disp, "AHT20 Monitor", 0, 0);
		
		if (sensor_ok) {
			double t_val = sensor_value_to_double(&temp);
			double h_val = sensor_value_to_double(&humidity);

			snprintf(buf, sizeof(buf), "Temp: %.1f C", t_val);
			cfb_print(dev_disp, buf, 0, font_height + 5);

			snprintf(buf, sizeof(buf), "Humi: %.1f %%", h_val);
			cfb_print(dev_disp, buf, 0, (font_height * 2) + 5);
		} else {
			cfb_print(dev_disp, "Sensor Error!", 0, font_height + 5);
			
			// 如果出错，打印简要提示
			if (!device_is_ready(dev_sensor)) {
				cfb_print(dev_disp, "Dev Not Ready", 0, (font_height * 2) + 5);
			} else {
				cfb_print(dev_disp, "Read Failed", 0, (font_height * 2) + 5);
			}
		}

		/* 简单的动态效果，证明系统没死机 */
		static int count = 0;
		struct cfb_position start = {0, 62};
		struct cfb_position end = {(count % 128), 63};
		cfb_draw_rect(dev_disp, &start, &end);
		count += 5;

		cfb_framebuffer_finalize(dev_disp);
		k_sleep(K_MSEC(100));
	}
	return 0;
}