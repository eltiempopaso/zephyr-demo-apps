
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/shell/shell.h>
#include <zephyr/logging/log.h>
#include <cstdlib>

LOG_MODULE_REGISTER(led_demo, LOG_LEVEL_INF);

#define LED_NODE    DT_ALIAS(demo_led)
#define BUTTON_NODE DT_ALIAS(demo_button)

#if !DT_NODE_EXISTS(LED_NODE) || !DT_NODE_EXISTS(BUTTON_NODE)
#error "Missing demo-led or demo-button DeviceTree alias"
#endif

static const struct gpio_dt_spec led =
    GPIO_DT_SPEC_GET(LED_NODE, gpios);

static const struct gpio_dt_spec button =
    GPIO_DT_SPEC_GET(BUTTON_NODE, gpios);

static const int frequencies[] = {1, 2, 5, 10};
static int frequency_index;

static struct gpio_callback button_cb;

static struct k_timer led_timer;

/* Timer callback: toggle LED */
static void timer_handler(struct k_timer *timer)
{
    gpio_pin_toggle_dt(&led);
}

/* Update blinking frequency */
static void set_frequency(int hz)
{
    int period_ms = 1000 / (2 * hz);

    k_timer_start(&led_timer,
                  K_MSEC(period_ms),
                  K_MSEC(period_ms));

    LOG_INF("LED frequency: %d Hz", hz);
}

/* Button interrupt callback */
static void button_pressed(const struct device *dev,
                           struct gpio_callback *cb,
                           uint32_t pins)
{
    ARG_UNUSED(dev);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);

    frequency_index++;

    if (frequency_index >= ARRAY_SIZE(frequencies)) {
        frequency_index = 0;
    }

    set_frequency(frequencies[frequency_index]);
}

/* Shell: led status */
static int cmd_led_status(const struct shell *sh,
                          size_t argc, char **argv)
{
    shell_print(sh, "Frequency: %d Hz",
                frequencies[frequency_index]);

    return 0;
}

/* Shell: led freq <hz> */
static int cmd_led_freq(const struct shell *sh,
                        size_t argc, char **argv)
{
    int hz = 0;

    if (argc != 2) {
        shell_error(sh, "Usage: led freq <1|2|5|10>");
        return -EINVAL;
    }

    hz = atoi(argv[1]);

    for (size_t i = 0; i < ARRAY_SIZE(frequencies); i++) {
        if (frequencies[i] == hz) {
            frequency_index = i;
            set_frequency(hz);
            return 0;
        }
    }

    shell_error(sh, "Supported frequencies: 1, 2, 5, 10");
    return -EINVAL;
}

SHELL_STATIC_SUBCMD_SET_CREATE(led_commands,
    SHELL_CMD(status, NULL, "Show LED status", cmd_led_status),
    SHELL_CMD(freq, NULL, "Set LED frequency", cmd_led_freq),
    SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(led, &led_commands, "LED control", NULL);


//////////////////////////////////////////////////////////////////////////////////////////////


int main(void)
{
    int ret;

    if (!gpio_is_ready_dt(&led) ||
        !gpio_is_ready_dt(&button)) {
        LOG_ERR("GPIO devices not ready");
        return -ENODEV;
    }

    ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        LOG_ERR("LED configuration failed");
        return ret;
    }

    ret = gpio_pin_configure_dt(&button, GPIO_INPUT);
    if (ret < 0) {
        LOG_ERR("Button configuration failed");
        return ret;
    }

    ret = gpio_pin_interrupt_configure_dt(
        &button, GPIO_INT_EDGE_TO_ACTIVE);

    if (ret < 0) {
        LOG_ERR("Button interrupt configuration failed");
        return ret;
    }

    gpio_init_callback(&button_cb,
                       button_pressed,
                       BIT(button.pin));

    gpio_add_callback(button.port, &button_cb);

    k_timer_init(&led_timer, timer_handler, NULL);

    set_frequency(frequencies[frequency_index]);

    LOG_INF("Zephyr LED demo started");

    return 0;
}
