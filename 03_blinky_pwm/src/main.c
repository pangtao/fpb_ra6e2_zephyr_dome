/*
 * Copyright (c) 2016 Intel Corporation
 * Copyright (c) 2020 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Sample app to demonstrate PWM Fan Control.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/device.h>
#include <zephyr/drivers/pwm.h>

/* 
 * 获取设备树中的 pwm-led0 别名
 * 注意：根据之前的 Overlay 配置，这对应 P408 引脚
 */
static const struct pwm_dt_spec pwm_fan = PWM_DT_SPEC_GET(DT_ALIAS(pwm_led0));


#define FAN_PERIOD PWM_MSEC(100)

/* 每次循环增加的占空比百分数 */
#define STEP_PCT   5

/* 每次速度变化的间隔时间 (毫秒) */
#define SLEEP_MS   500

int main(void)
{
	int ret;
	uint8_t duty_cycle = 0;   // 当前占空比 (0-100)
	uint32_t pulse_width = 0; // 实际脉宽时间

	printk("PWM Fan Control Sample\n");

	/* 检查设备是否就绪 */
	if (!pwm_is_ready_dt(&pwm_fan)) {
		printk("Error: PWM device %s is not ready\n",
		       pwm_fan.dev->name);
		return 0;
	}

	printk("Starting fan control on channel %d...\n", pwm_fan.channel);

	/* 初始测试：设置周期，确硬件支持 */
	ret = pwm_set_dt(&pwm_fan, FAN_PERIOD, 0);
	if (ret) {
		printk("Error: PWM device does not support period %llu\n", FAN_PERIOD);
		return 0;
	}

	while (1) {
		/* 计算脉宽: (周期 * 百分比) / 100 */
		pulse_width = (uint32_t)((uint64_t)FAN_PERIOD * duty_cycle / 100U);

		/* 设置 PWM: 周期固定，改变脉宽 */
		ret = pwm_set_dt(&pwm_fan, FAN_PERIOD, pulse_width);
		if (ret) {
			printk("Error %d: failed to set pulse width\n", ret);
			return 0;
		}

		printk("Fan Speed: %d%% (Pulse: %u ns)\n", duty_cycle, pulse_width);

		/* 增加速度 */
		duty_cycle += STEP_PCT;

		/* 如果超过 100%，重置为 0 (或者设置为 30 作为一个最低启动速度) */
		if (duty_cycle > 100) {
			duty_cycle = 0; 
            printk(">> Resetting cycle <<\n");
		}

		/* 延时，控制变化速率 */
		k_sleep(K_MSEC(SLEEP_MS));
	}
	return 0;
}