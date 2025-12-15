/*
 * Copyright (c) 2024 Renesas Electronics Corporation
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

/* ================= 配置区域 ================= */

/* 1. PWM 配置 */
static const struct pwm_dt_spec pwm_fan = PWM_DT_SPEC_GET(DT_ALIAS(pwm_led0));
#define FAN_PERIOD      PWM_MSEC(20)
#define STEP_PCT        5

/* 2. 按键配置 (S1) */
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(DT_ALIAS(sw0), gpios);
static struct gpio_callback button_cb_data;

/* ================= 全局变量 ================= */

static uint8_t duty_cycle = 0;
static int64_t last_time = 0;

/* ================= 函数实现 ================= */

void update_fan_speed(void)
{
	int ret;
	uint32_t pulse_width;

	pulse_width = (uint32_t)((uint64_t)FAN_PERIOD * duty_cycle / 100U);

	ret = pwm_set_dt(&pwm_fan, FAN_PERIOD, pulse_width);
	if (ret) {
		printk("Error: Failed to set PWM\n");
		return;
	}
	printk("Speed: %d%% (Pulse: %u ns)\n", duty_cycle, pulse_width);
}

void button_pressed(const struct device *dev, struct gpio_callback *cb,
		    uint32_t pins)
{
	int64_t now = k_uptime_get();

	/* 
	 * 消抖逻辑：
	 * 如果距离上次中断小于 200ms，认为是抖动，直接忽略
	 */
	if ((now - last_time) < 200) {
		return;
	}
	last_time = now;

	/* 
	 * 再次读取引脚物理电平，确保是按下状态 (逻辑 Active)
	 * 防止松手时的反向电动势或噪声误触发
	 */
	if (!gpio_pin_get_dt(&button)) {
		// 如果读取发现不是 Active 状态 (例如已经松手了)，则不处理
		// 注意：gpio_pin_get_dt 返回逻辑值 (1=按下)
		// 但如果在中断瞬间读取稍微有延迟，也可以去掉这个判断
		// return; 
	}

	duty_cycle += STEP_PCT;
	if (duty_cycle > 100) {
		duty_cycle = 0;
		printk(">> Cycle Reset <<\n");
	}

	update_fan_speed();
}

int main(void)
{
	int ret;

	printk("PWM Fan Control via Button (S1) - PullUp Fix\n");

	if (!pwm_is_ready_dt(&pwm_fan)) {
		printk("Error: PWM device not ready\n");
		return 0;
	}

	if (!gpio_is_ready_dt(&button)) {
		printk("Error: Button device not ready\n");
		return 0;
	}

	/* 
	 * 【关键修改】：显式添加 GPIO_PULL_UP 标志 
	 * 即使 DTS 里写了，这里强制加上能防止悬空导致的乱触发
	 */
	ret = gpio_pin_configure_dt(&button, GPIO_INPUT | GPIO_PULL_UP);
	if (ret != 0) {
		printk("Error: Failed to configure pin\n");
		return 0;
	}

	/* 
	 * 配置为边沿触发
	 * GPIO_INT_EDGE_TO_ACTIVE: 当按键按下时触发 (物理 High -> Low)
	 */
	ret = gpio_pin_interrupt_configure_dt(&button, GPIO_INT_EDGE_TO_ACTIVE);
	if (ret != 0) {
		printk("Error: Failed to configure interrupt\n");
		return 0;
	}

	gpio_init_callback(&button_cb_data, button_pressed, BIT(button.pin));
	gpio_add_callback(button.port, &button_cb_data);

	/* 初始状态 */
	duty_cycle = 0;
	update_fan_speed();

	while (1) {
		k_sleep(K_FOREVER);
	}
	return 0;
}