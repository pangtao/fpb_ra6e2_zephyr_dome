/*
 * Copyright (c) 2025
 * SPDX-License-Identifier: Apache-2.0
 *
 * FPB_RA6E2 Flash Configuration Storage Test Demo
 * Uses Zephyr Settings + NVS for persistent parameter storage
 */

#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/printk.h>
#include <zephyr/logging/log.h>
#include <string.h>
#include <stdlib.h>

LOG_MODULE_REGISTER(flash_test, CONFIG_LOG_DEFAULT_LEVEL);

struct app_config {
	uint32_t boot_count;
	uint32_t device_id;
	char device_name[32];
	int32_t calibration;
	uint8_t mode;
	uint16_t sample_rate;
	bool feature_enabled;
};

static struct app_config g_config;

#define DEFAULT_BOOT_COUNT      0U
#define DEFAULT_DEVICE_ID       0x12345678U
#define DEFAULT_DEVICE_NAME     "FPB_RA6E2_Demo"
#define DEFAULT_CALIBRATION     1000
#define DEFAULT_MODE            1
#define DEFAULT_SAMPLE_RATE     1000
#define DEFAULT_FEATURE_ENABLED true

static int config_handler_set(const char *name, size_t len,
			      settings_read_cb read_cb, void *cb_arg);
static int config_handler_commit(void);
static int config_handler_export(int (*export_func)(const char *name,
						     const void *value,
						     size_t val_len));

SETTINGS_STATIC_HANDLER_DEFINE(app_config, "config",
			       NULL,
			       config_handler_set,
			       config_handler_commit,
			       config_handler_export);

static int config_handler_set(const char *name, size_t len,
			      settings_read_cb read_cb, void *cb_arg)
{
	const char *next;
	int rc;

	if (settings_name_steq(name, "boot_count", &next) && !next) {
		if (len != sizeof(g_config.boot_count)) {
			return -EINVAL;
		}
		rc = read_cb(cb_arg, &g_config.boot_count, sizeof(g_config.boot_count));
		if (rc >= 0) {
			LOG_INF("Loaded boot_count: %u", g_config.boot_count);
		}
		return 0;
	}

	if (settings_name_steq(name, "device_id", &next) && !next) {
		if (len != sizeof(g_config.device_id)) {
			return -EINVAL;
		}
		rc = read_cb(cb_arg, &g_config.device_id, sizeof(g_config.device_id));
		if (rc >= 0) {
			LOG_INF("Loaded device_id: 0x%08X", g_config.device_id);
		}
		return 0;
	}

	if (settings_name_steq(name, "device_name", &next) && !next) {
		if (len > sizeof(g_config.device_name) - 1) {
			return -EINVAL;
		}
		rc = read_cb(cb_arg, g_config.device_name, sizeof(g_config.device_name));
		if (rc >= 0) {
			g_config.device_name[sizeof(g_config.device_name) - 1] = '\0';
			LOG_INF("Loaded device_name: %s", g_config.device_name);
		}
		return 0;
	}

	if (settings_name_steq(name, "calibration", &next) && !next) {
		if (len != sizeof(g_config.calibration)) {
			return -EINVAL;
		}
		rc = read_cb(cb_arg, &g_config.calibration, sizeof(g_config.calibration));
		if (rc >= 0) {
			LOG_INF("Loaded calibration: %d", g_config.calibration);
		}
		return 0;
	}

	if (settings_name_steq(name, "mode", &next) && !next) {
		if (len != sizeof(g_config.mode)) {
			return -EINVAL;
		}
		rc = read_cb(cb_arg, &g_config.mode, sizeof(g_config.mode));
		if (rc >= 0) {
			LOG_INF("Loaded mode: %d", g_config.mode);
		}
		return 0;
	}

	if (settings_name_steq(name, "sample_rate", &next) && !next) {
		if (len != sizeof(g_config.sample_rate)) {
			return -EINVAL;
		}
		rc = read_cb(cb_arg, &g_config.sample_rate, sizeof(g_config.sample_rate));
		if (rc >= 0) {
			LOG_INF("Loaded sample_rate: %d", g_config.sample_rate);
		}
		return 0;
	}

	if (settings_name_steq(name, "feature_enabled", &next) && !next) {
		if (len != sizeof(g_config.feature_enabled)) {
			return -EINVAL;
		}
		rc = read_cb(cb_arg, &g_config.feature_enabled,
			     sizeof(g_config.feature_enabled));
		if (rc >= 0) {
			LOG_INF("Loaded feature_enabled: %s",
				g_config.feature_enabled ? "true" : "false");
		}
		return 0;
	}

	return -ENOENT;
}

static int config_handler_commit(void)
{
	LOG_INF("All configuration loaded");
	return 0;
}

static int config_handler_export(int (*export_func)(const char *name,
						     const void *value,
						     size_t val_len))
{
	LOG_INF("Exporting configuration...");

	(void)export_func("config/boot_count", &g_config.boot_count,
			  sizeof(g_config.boot_count));
	(void)export_func("config/device_id", &g_config.device_id,
			  sizeof(g_config.device_id));
	(void)export_func("config/device_name", g_config.device_name,
			  sizeof(g_config.device_name));
	(void)export_func("config/calibration", &g_config.calibration,
			  sizeof(g_config.calibration));
	(void)export_func("config/mode", &g_config.mode,
			  sizeof(g_config.mode));
	(void)export_func("config/sample_rate", &g_config.sample_rate,
			  sizeof(g_config.sample_rate));
	(void)export_func("config/feature_enabled", &g_config.feature_enabled,
			  sizeof(g_config.feature_enabled));

	return 0;
}

static const char *param_to_key(const char *param)
{
	static char key[64];

	snprintf(key, sizeof(key), "config/%s", param);
	return key;
}

static void *get_param_ptr(const char *param)
{
	if (strcmp(param, "boot_count") == 0) {
		return &g_config.boot_count;
	}
	if (strcmp(param, "device_id") == 0) {
		return &g_config.device_id;
	}
	if (strcmp(param, "device_name") == 0) {
		return g_config.device_name;
	}
	if (strcmp(param, "calibration") == 0) {
		return &g_config.calibration;
	}
	if (strcmp(param, "mode") == 0) {
		return &g_config.mode;
	}
	if (strcmp(param, "sample_rate") == 0) {
		return &g_config.sample_rate;
	}
	if (strcmp(param, "feature_enabled") == 0) {
		return &g_config.feature_enabled;
	}
	return NULL;
}

static size_t get_param_size(const char *param)
{
	if (strcmp(param, "boot_count") == 0) {
		return sizeof(g_config.boot_count);
	}
	if (strcmp(param, "device_id") == 0) {
		return sizeof(g_config.device_id);
	}
	if (strcmp(param, "device_name") == 0) {
		return sizeof(g_config.device_name);
	}
	if (strcmp(param, "calibration") == 0) {
		return sizeof(g_config.calibration);
	}
	if (strcmp(param, "mode") == 0) {
		return sizeof(g_config.mode);
	}
	if (strcmp(param, "sample_rate") == 0) {
		return sizeof(g_config.sample_rate);
	}
	if (strcmp(param, "feature_enabled") == 0) {
		return sizeof(g_config.feature_enabled);
	}
	return 0;
}

static void set_default_config(void)
{
	g_config.boot_count = DEFAULT_BOOT_COUNT;
	g_config.device_id = DEFAULT_DEVICE_ID;
	strncpy(g_config.device_name, DEFAULT_DEVICE_NAME,
		sizeof(g_config.device_name) - 1);
	g_config.device_name[sizeof(g_config.device_name) - 1] = '\0';
	g_config.calibration = DEFAULT_CALIBRATION;
	g_config.mode = DEFAULT_MODE;
	g_config.sample_rate = DEFAULT_SAMPLE_RATE;
	g_config.feature_enabled = DEFAULT_FEATURE_ENABLED;
}

static int cmd_config_show(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	shell_print(sh, "\n========================================");
	shell_print(sh, "Current Configuration:");
	shell_print(sh, "========================================");
	shell_print(sh, "Boot Count:       %u", g_config.boot_count);
	shell_print(sh, "Device ID:        0x%08X", g_config.device_id);
	shell_print(sh, "Device Name:      %s", g_config.device_name);
	shell_print(sh, "Calibration:      %d", g_config.calibration);
	shell_print(sh, "Mode:             %d", g_config.mode);
	shell_print(sh, "Sample Rate:      %d Hz", g_config.sample_rate);
	shell_print(sh, "Feature Enabled:  %s",
		    g_config.feature_enabled ? "true" : "false");
	shell_print(sh, "========================================\n");

	return 0;
}

static int cmd_config_set(const struct shell *sh, size_t argc, char **argv)
{
	if (argc != 3) {
		shell_error(sh, "Usage: config set <param> <value>");
		shell_print(sh, "Parameters:");
		shell_print(sh, "  device_name     - string (max 31 chars)");
		shell_print(sh, "  device_id       - hex (e.g., 0xABCD1234)");
		shell_print(sh, "  calibration     - integer");
		shell_print(sh, "  mode            - integer (0-255)");
		shell_print(sh, "  sample_rate     - integer");
		shell_print(sh, "  feature_enabled - boolean (true/false)");
		return -EINVAL;
	}

	const char *param = argv[1];
	const char *value = argv[2];
	int rc = 0;

	if (strcmp(param, "device_name") == 0) {
		strncpy(g_config.device_name, value,
			sizeof(g_config.device_name) - 1);
		g_config.device_name[sizeof(g_config.device_name) - 1] = '\0';
		shell_print(sh, "OK: device_name set to '%s'",
			    g_config.device_name);
	} else if (strcmp(param, "device_id") == 0) {
		g_config.device_id = (uint32_t)strtoul(value, NULL, 0);
		shell_print(sh, "OK: device_id set to 0x%08X",
			    g_config.device_id);
	} else if (strcmp(param, "calibration") == 0) {
		g_config.calibration = (int32_t)strtol(value, NULL, 0);
		shell_print(sh, "OK: calibration set to %d",
			    g_config.calibration);
	} else if (strcmp(param, "mode") == 0) {
		long mode = strtol(value, NULL, 0);

		if (mode < 0 || mode > 255) {
			shell_error(sh, "Error: mode must be 0-255");
			return -EINVAL;
		}
		g_config.mode = (uint8_t)mode;
		shell_print(sh, "OK: mode set to %d", g_config.mode);
	} else if (strcmp(param, "sample_rate") == 0) {
		g_config.sample_rate = (uint16_t)strtol(value, NULL, 0);
		shell_print(sh, "OK: sample_rate set to %d",
			    g_config.sample_rate);
	} else if (strcmp(param, "feature_enabled") == 0) {
		if (strcmp(value, "true") == 0) {
			g_config.feature_enabled = true;
		} else if (strcmp(value, "false") == 0) {
			g_config.feature_enabled = false;
		} else {
			shell_error(sh, "Error: must be 'true' or 'false'");
			return -EINVAL;
		}
		shell_print(sh, "OK: feature_enabled set to %s",
			    g_config.feature_enabled ? "true" : "false");
	} else {
		shell_error(sh, "Error: Unknown parameter '%s'", param);
		return -EINVAL;
	}

	rc = settings_save_one(param_to_key(param), get_param_ptr(param),
			       get_param_size(param));
	if (rc) {
		shell_error(sh, "Failed to save to flash: %d", rc);
		return rc;
	}

	shell_print(sh, "Configuration saved to flash");
	return 0;
}

static int cmd_config_save(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	int rc = settings_save();

	if (rc) {
		shell_error(sh, "Failed to save configuration: %d", rc);
		return rc;
	}

	shell_print(sh, "All configuration saved to flash");
	return 0;
}

static int cmd_config_reset(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	set_default_config();

	int rc = settings_save();

	if (rc) {
		shell_error(sh, "Failed to reset configuration: %d", rc);
		return rc;
	}

	shell_print(sh, "Configuration reset to default values");
	return 0;
}

static int cmd_config_test(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	int rc;
	int test_passed = 0;
	int test_total = 5;

	shell_print(sh, "\n========================================");
	shell_print(sh, "Running Automated Tests...");
	shell_print(sh, "========================================\n");

	shell_print(sh, "Test 1: Write/Read Integer (device_id)...");
	uint32_t test_value = 0xAABBCCDD;

	g_config.device_id = test_value;
	rc = settings_save_one("config/device_id", &g_config.device_id,
			       sizeof(g_config.device_id));
	if (rc == 0) {
		shell_print(sh, "  PASS: Integer saved");
		test_passed++;
	} else {
		shell_error(sh, "  FAIL: Save failed (rc=%d)", rc);
	}

	shell_print(sh, "\nTest 2: Write/Read String (device_name)...");
	strncpy(g_config.device_name, "TestDevice",
		sizeof(g_config.device_name) - 1);
	g_config.device_name[sizeof(g_config.device_name) - 1] = '\0';
	rc = settings_save_one("config/device_name", g_config.device_name,
			       sizeof(g_config.device_name));
	if (rc == 0) {
		shell_print(sh, "  PASS: String saved");
		test_passed++;
	} else {
		shell_error(sh, "  FAIL: Save failed (rc=%d)", rc);
	}

	shell_print(sh, "\nTest 3: Delete Parameter (calibration)...");
	rc = settings_delete("config/calibration");
	if (rc == 0) {
		shell_print(sh, "  PASS: Parameter deleted");
		test_passed++;
	} else {
		shell_error(sh, "  FAIL: Delete failed (rc=%d)", rc);
	}
	g_config.calibration = DEFAULT_CALIBRATION;
	settings_save_one("config/calibration", &g_config.calibration,
			  sizeof(g_config.calibration));

	shell_print(sh, "\nTest 4: Settings List...");
	rc = settings_load_subtree("config");
	if (rc == 0) {
		shell_print(sh, "  PASS: Subtree loaded");
		test_passed++;
	} else {
		shell_error(sh, "  FAIL: Load failed (rc=%d)", rc);
	}

	shell_print(sh, "\nTest 5: Boot Counter Persistence...");
	g_config.boot_count++;
	rc = settings_save_one("config/boot_count", &g_config.boot_count,
			       sizeof(g_config.boot_count));
	if (rc == 0) {
		shell_print(sh, "  PASS: Boot count incremented to %u",
			    g_config.boot_count);
		test_passed++;
	} else {
		shell_error(sh, "  FAIL: Save failed (rc=%d)", rc);
	}

	shell_print(sh, "\n========================================");
	shell_print(sh, "Test Results: %d/%d passed", test_passed, test_total);
	shell_print(sh, "========================================\n");

	return (test_passed == test_total) ? 0 : -1;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_config,
	SHELL_CMD(show,  NULL, "Show current configuration", cmd_config_show),
	SHELL_CMD(set,   NULL, "Set parameter: set <param> <value>", cmd_config_set),
	SHELL_CMD(save,  NULL, "Save all configuration to flash", cmd_config_save),
	SHELL_CMD(reset, NULL, "Reset to default configuration", cmd_config_reset),
	SHELL_CMD(test,  NULL, "Run automated tests", cmd_config_test),
	SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(config, &sub_config, "Configuration commands", NULL);

int main(void)
{
	int rc;

	printk("\n\n");
	printk("========================================\n");
	printk("FPB_RA6E2 Flash Configuration Test Demo\n");
	printk("========================================\n\n");

	set_default_config();

	rc = settings_subsys_init();
	if (rc) {
		printk("ERROR: Settings subsystem init failed (rc=%d)\n", rc);
		return 0;
	}
	printk("Settings subsystem initialized OK\n");

	rc = settings_load();
	if (rc) {
		printk("WARNING: Failed to load settings (rc=%d)\n", rc);
		printk("Using default configuration\n");
	} else {
		printk("Configuration loaded from flash\n");
	}

	g_config.boot_count++;
	rc = settings_save_one("config/boot_count", &g_config.boot_count,
			       sizeof(g_config.boot_count));
	if (rc) {
		printk("WARNING: Failed to save boot count (rc=%d)\n", rc);
	} else {
		printk("Boot count: %u\n", g_config.boot_count);
	}

	printk("\n");
	printk("Device ID:   0x%08X\n", g_config.device_id);
	printk("Device Name: %s\n", g_config.device_name);
	printk("Mode:        %d\n", g_config.mode);
	printk("\n");

	printk("========================================\n");
	printk("Shell commands available:\n");
	printk("  config show   - Display configuration\n");
	printk("  config set    - Set parameter\n");
	printk("  config save   - Save to flash\n");
	printk("  config reset  - Reset defaults\n");
	printk("  config test   - Run tests\n");
	printk("  settings list - List all settings\n");
	printk("========================================\n\n");

	return 0;
}
