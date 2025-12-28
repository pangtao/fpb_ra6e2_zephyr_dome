/*
 * Copyright (c) 2024-2025 Renesas Electronics Corporation
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>
#include <zephyr/version.h>

#define WDT_NODE DT_ALIAS(watchdog0)
#define LED0_NODE DT_ALIAS(led0)

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED0_NODE, gpios);

int main(void)
{
	int err;
	int wdt_channel_id;
	const struct device *const wdt = DEVICE_DT_GET(WDT_NODE);

	printk("\n\n*** Watchdog Test on FPB-RA6E2 (Fixed) ***\n");
	printk("Zephyr Version: %s\n", KERNEL_VERSION_STRING);

	if (!device_is_ready(wdt)) {
		printk("Error: Watchdog device not ready\n");
		return 0;
	}

	if (!gpio_is_ready_dt(&led)) {
		printk("Error: GPIO device not ready\n");
		return 0;
	}
	gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);

	/* 
	 * 关键修改 1: 设置超时时间为 2000ms (2秒)。
	 * 原因: RA 系列硬件最大超时通常只有 ~2.6秒 (取决于 PCLKB)。
	 * 请求 5000ms 会导致配置异常或回退到极短时间。
	 */
	struct wdt_timeout_cfg wdt_config = {
		.window.min = 0U,
		.window.max = 2000U, 
		.callback = NULL, 
		.flags = WDT_FLAG_RESET_SOC,
	};

	wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
	if (wdt_channel_id < 0) {
		printk("Watchdog install failed: %d\n", wdt_channel_id);
		return 0;
	}

	/* 
	 * 关键修改 2: 选项传 0。
	 * 避免使用不支持的 WDT_OPT_PAUSE_IN_SLEEP。
	 */
	err = wdt_setup(wdt, 0);
	if (err < 0) {
		printk("Watchdog setup failed: %d\n", err);
		return 0;
	}

	printk("Watchdog started. Max timeout set to 2000ms.\n");
	printk("Feeding quickly (every 300ms)...\n");

	/* 
	 * 关键修改 3: 缩短喂狗间隔到 300ms。
	 * 确保在任何硬件档位（0.6s / 1.3s / 2.6s）下都能存活。
	 */
	for (int i = 20; i > 0; i--) {
		wdt_feed(wdt, wdt_channel_id);
		gpio_pin_toggle_dt(&led);
		
		/* 打印少量信息以免串口阻塞影响喂狗 */
		if (i % 5 == 0) {
			printk("Feeding... (%d)\n", i);
		}
		
		k_msleep(300); 
	}

	printk("Stop feeding! System should reset in ~2 seconds...\n");
	
	/* 停止喂狗，等待复位 */
	while (1) {
		k_msleep(100);
	}

	return 0;
}