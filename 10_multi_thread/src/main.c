#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/dac.h>
#include <zephyr/drivers/gpio.h>
#include <stdio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(multi_thread_demo, LOG_LEVEL_INF);

/* ================= 硬件配置定义 ================= */

/* ADC: AN011 (P013) */
const struct device *adc_dev = DEVICE_DT_GET(DT_NODELABEL(adc0));
#define ADC_CH 11

/* DAC: DA0 (P014) */
const struct device *dac_dev = DEVICE_DT_GET(DT_NODELABEL(dac0));
#define DAC_CH 0

/* LED1 (用于指示心跳) */
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_NODELABEL(led1), gpios);

/* ================= 线程间通信 (IPC) ================= */

/* 定义传递的数据结构 */
struct sensor_data_t {
	uint32_t timestamp; /* 时间戳 */
	int16_t  value;     /* ADC 数值 */
};

/* 定义消息队列: 可容纳 10 个 sensor_data_t 结构体 */
K_MSGQ_DEFINE(sensor_msgq, sizeof(struct sensor_data_t), 10, 4);

/* ================= 线程配置 ================= */

/* 堆栈大小 */
#define STACK_SIZE_GEN   1024
#define STACK_SIZE_ADC   1024
#define STACK_SIZE_UI    2048

/* 优先级 (数字越小优先级越高) */
#define PRIORITY_GEN     2  /* 最高：保证波形稳定 */
#define PRIORITY_ADC     5  /* 中等：数据采集 */
#define PRIORITY_UI      7  /* 最低：显示刷新 */

/* ================= 辅助函数 ================= */

static int setup_hw(void)
{
	if (!device_is_ready(adc_dev) || !device_is_ready(dac_dev)) return -1;

	/* Setup ADC */
	struct adc_channel_cfg ch_cfg = {
		.gain = ADC_GAIN_1, .reference = ADC_REF_INTERNAL,
		.acquisition_time = ADC_ACQ_TIME_DEFAULT, .channel_id = ADC_CH,
	};
	adc_channel_setup(adc_dev, &ch_cfg);

	/* Setup DAC */
	struct dac_channel_cfg dac_cfg = { .channel_id = DAC_CH, .resolution = 12 };
	dac_channel_setup(dac_dev, &dac_cfg);

	/* Setup LED */
	gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);

	return 0;
}

/* ================= 🧵 线程 1: 波形生成 (High Priority) ================= */
/* 
 * 任务：快速生成 DAC 信号
 * 目的：演示高优先级线程不受低优先级线程阻塞的影响
 */
void wave_gen_thread(void *p1, void *p2, void *p3)
{
	int32_t val = 0;
	int step = 100;
	int dir = 1;

	LOG_INF("[Thread GEN] Started (Prio: %d)", PRIORITY_GEN);

	while (1) {
		/* 生成三角波逻辑 */
		if (dir) {
			val += step;
			if (val >= 4000) dir = 0;
		} else {
			val -= step;
			if (val <= 100) dir = 1;
		}

		/* 写入 DAC (Zephyr 4.x API) */
		dac_write_value(dac_dev, DAC_CH, (uint32_t)val);

		/* 
		 * 休眠 10ms。
		 * 即使 UI 线程刷新屏幕需要 100ms，系统也会在 10ms 后
		 * 立即打断 UI 线程，切回到这里执行，保证波形连续。
		 */
		k_sleep(K_MSEC(10));
	}
}

/* ================= 🧵 线程 2: 采样处理 (Medium Priority) ================= */
/* 
 * 任务：读取 ADC 并发送到消息队列
 */
void sampler_thread(void *p1, void *p2, void *p3)
{
	struct sensor_data_t data;
	int16_t buf;
	struct adc_sequence seq = {
		.channels = BIT(ADC_CH), .buffer = &buf,
		.buffer_size = sizeof(buf), .resolution = 12,
	};

	LOG_INF("[Thread ADC] Started (Prio: %d)", PRIORITY_ADC);

	while (1) {
		/* 1. 读取硬件 */
		adc_read(adc_dev, &seq);
		if (buf < 0) buf = 0;

		/* 2. 打包数据 */
		data.timestamp = k_uptime_get_32();
		data.value = buf;

		/* 3. 发送到消息队列 (如果队列满了，不等待直接丢弃，保证实时性) */
		int ret = k_msgq_put(&sensor_msgq, &data, K_NO_WAIT);
		if (ret != 0) {
			LOG_WRN("MsgQ Full! Dropping data.");
		}

		/* 采样率控制: 100ms */
		k_sleep(K_MSEC(100));
	}
}

/* ================= 🧵 线程 3: UI 显示 (Low Priority) ================= */
/* 
 * 任务：接收数据并显示
 * 目的：模拟耗时任务
 */
void ui_thread(void *p1, void *p2, void *p3)
{
	const struct device *disp = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	struct sensor_data_t data;
	uint8_t font_h;
	char buf[32];
	int prev_x = 0, prev_y = 60; // 用于画简单的曲线

	if (!device_is_ready(disp)) return;
	
	cfb_framebuffer_init(disp);
	display_blanking_off(disp);
	cfb_framebuffer_set_font(disp, 0);
	cfb_get_font_size(disp, 0, NULL, &font_h);

	LOG_INF("[Thread UI ] Started (Prio: %d)", PRIORITY_UI);

	while (1) {
		/* 
		 * 等待消息队列数据。
		 * K_FOREVER 表示如果没有数据，此线程将进入阻塞状态，完全不消耗 CPU。
		 */
		if (k_msgq_get(&sensor_msgq, &data, K_FOREVER) == 0) {
			
			/* === 模拟 UI 渲染 (通常较慢) === */
			cfb_framebuffer_clear(disp, false);

			/* 标题栏 */
			cfb_print(disp, "Multi-Thread OS", 0, 0);

			/* 显示数据 */
			snprintf(buf, sizeof(buf), "Time: %d ms", data.timestamp);
			cfb_print(disp, buf, 0, font_h + 2);

			snprintf(buf, sizeof(buf), "ADC:  %d", data.value);
			cfb_print(disp, buf, 0, (font_h * 2) + 4);

			/* 绘制一个简单的动态点/线来表示电压 */
			int y = 60 - (data.value * 40 / 4095); // 映射高度
			// 画个矩形表示当前电平
			struct cfb_position start = {0, y};
			struct cfb_position end = {10, 63};
			cfb_draw_rect(disp, &start, &end);

			/* 显示当前线程优先级信息 */
			cfb_print(disp, "GEN>ADC>UI", 64, 54);

			cfb_framebuffer_finalize(disp);

			/* 
			 * 注意：UI 线程不需要显式 k_sleep，
			 * 因为它的运行速度受限于 k_msgq_get (取决于 ADC 线程的生产速度)
			 */
		}
	}
}

/* ================= 静态创建线程 ================= */

K_THREAD_DEFINE(gen_tid, STACK_SIZE_GEN, wave_gen_thread, NULL, NULL, NULL,
		PRIORITY_GEN, 0, 0);

K_THREAD_DEFINE(adc_tid, STACK_SIZE_ADC, sampler_thread, NULL, NULL, NULL,
		PRIORITY_ADC, 0, 0);

K_THREAD_DEFINE(ui_tid,  STACK_SIZE_UI,  ui_thread,       NULL, NULL, NULL,
		PRIORITY_UI,  0, 0);

/* ================= 主函数 ================= */

int main(void)
{
	/* 主函数其实也是一个线程，但在这里我们只负责初始化硬件 */
	LOG_INF("System Booting...");

	if (setup_hw() != 0) {
		LOG_ERR("Hardware init failed!");
		return 0;
	}

	LOG_INF("Hardware Ready. Main thread entering loop.");

	/* 主线程变身为心跳指示器 */
	while (1) {
		gpio_pin_toggle_dt(&led);
		k_sleep(K_MSEC(500));
	}
	return 0;
}
