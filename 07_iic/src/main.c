#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i3c.h> 
#include <zephyr/drivers/display.h>
#include <zephyr/display/cfb.h>
#include <zephyr/logging/log.h>
#include <stdio.h>

LOG_MODULE_REGISTER(app_main, LOG_LEVEL_INF);

#define APDS9930_ADDR       0x39
#define CMD_BYTE            0x80
#define REG_ID              0x12
#define REG_ENABLE          0x00
#define REG_Ch0DATAL        0x14

/* 获取总线设备 */
const struct device *i3c_bus = DEVICE_DT_GET(DT_NODELABEL(i3c0));

/* 定义一个全局指针指向描述符 */
static struct i3c_device_desc *target_apds = NULL;

/* ================== APDS-9930 驱动函数 (强制 I3C API) ================== */

static int apds_i3c_read_byte(uint8_t reg, uint8_t *val)
{
    if (!target_apds) return -ENODEV;

    struct i3c_msg msgs[2];
    uint8_t cmd = CMD_BYTE | reg;

    /* 消息1: 写入寄存器地址 */
    msgs[0].buf = &cmd;
    msgs[0].len = 1;
    msgs[0].flags = I3C_MSG_WRITE; 

    /* 消息2: 读取数据 */
    msgs[1].buf = val;
    msgs[1].len = 1;
    msgs[1].flags = I3C_MSG_READ | I3C_MSG_STOP;

    /* 调用 I3C 传输接口 */
    return i3c_transfer(target_apds, msgs, 2);
}

static int apds_i3c_write_byte(uint8_t reg, uint8_t value)
{
    if (!target_apds) return -ENODEV;

    struct i3c_msg msg;
    uint8_t buf[2] = { CMD_BYTE | reg, value };

    msg.buf = buf;
    msg.len = 2;
    msg.flags = I3C_MSG_WRITE | I3C_MSG_STOP;

    return i3c_transfer(target_apds, &msg, 1);
}

/* ================== 初始化逻辑 ================== */

int apds9930_init(void)
{
    if (!device_is_ready(i3c_bus)) {
        LOG_ERR("I3C Bus not ready");
        return -1;
    }

    /* 
     * 【步骤 1】手动构造搜索 ID。
     * 根据 RA6E2 ELC 定义，LVR 设为 0x00 匹配 I2C 模式。
     */
    struct i3c_device_id search_id = {
        .static_addr = APDS9930_ADDR,
        .lvr = 0x00  /* 必须与 Overlay 中的 LVR 一致 */
    };

    /* 
     * 【步骤 2】在总线注册列表中寻找描述符。
     * 这一步是为了获取瑞萨驱动已经“挂载”到 DAT 表中的那个指针。
     */
    target_apds = i3c_device_find(i3c_bus, &search_id);

    if (!target_apds) {
        LOG_ERR("Sensor 0x39 not found in DAT. Check Overlay!");
        return -ENODEV;
    }

    /* 
     * 【步骤 3】关键技巧 (The Hack)
     * 瑞萨驱动 i3c_renesas_ra_i3c_transfer 内部只查 dynamic_addr。
     * 我们手动把这个值改为 0x39。
     */
    target_apds->dynamic_addr = target_apds->static_addr;

    uint8_t chip_id = 0;
    int ret = apds_i3c_read_byte(REG_ID, &chip_id);
    if (ret) {
        LOG_ERR("I3C transfer failed: %d", ret);
        return ret;
    }

    LOG_INF("Sensor Detected via I3C API! ID: 0x%02X", chip_id);
    
    /* 配置传感器 */
    apds_i3c_write_byte(REG_ENABLE, 0x01); // Power ON
    
    return 0;
}

/* ================== 主循环 ================== */

int main(void)
{
    const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
    uint8_t id_val = 0;

    LOG_INF("Starting RA6E2 I3C Test...");

    if (!device_is_ready(display)) return 0;
    cfb_framebuffer_init(display);
    cfb_framebuffer_clear(display, true);

    if (apds9930_init() == 0) {
        cfb_print(display, "I3C Search OK", 0, 0);
    } else {
        cfb_print(display, "I3C Search FAIL", 0, 0);
    }
    
    cfb_framebuffer_finalize(display);

    while (1) {
        k_sleep(K_SECONDS(1));
    }
}