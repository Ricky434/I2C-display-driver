#include "asm-generic/errno-base.h"
#include "linux/dev_printk.h"
#include "linux/device/devres.h"
#include "linux/err.h"
#include "linux/mod_devicetable.h"
#include "linux/mutex.h"
#include "linux/printk.h"
#include "linux/stddef.h"
#include "linux/list.h"

#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/of.h>
#include <linux/backlight.h>
#include <linux/string.h>

#define DRIVER_NAME "doled"

static int doled_brightness = 128;

static struct backlight_device *bl_device;
static struct backlight_ops bl_ops;

struct doled_client_node {
    struct i2c_client *client;
    struct list_head list;
};
static LIST_HEAD(doled_client_list);
static DEFINE_MUTEX(doled_client_list_mutex);

struct doled_data {
    struct doled_client_node *pos_in_list;
};

/* Device logic */

static void test(struct i2c_client *client){
    // D/C# pin is used for SA0. SA0 is the last bit of the SSD1306 address
    // -> if D/C# is set to 0, address is 0x3C (il mio e' cosi)
    //
    // D/C pin for SA0 has nothing to do with D/C bit in control byte
    //
    // Control byte is [Co + D/C + 000000] (Co is continuation bit)
    // - If Co bit 0, then you can send continuous stream of data (if D/C = 1) or command (if D/C = 0).
    // - If Co bit is 1, then only one byte is allowed (can be command or data byte depending on D/C) after that another control byte required
    
    dev_info(&client->dev, "Turning display on");
    char commands[] = {0x00, 0x81, doled_brightness, 0xA5, 0xAF};
    int res = i2c_master_send(client, commands, sizeof(commands));
    if (res < sizeof(commands)) {
        dev_warn(&client->dev, "Brightness command failed: %d", res);
    }
}

static int update_doled_brightness(struct backlight_device *bl_device) {
    int brightness = bl_device->props.brightness;

    pr_info("%s: Setting brightness to: %d\n", DRIVER_NAME, brightness);
    doled_brightness = brightness;

    mutex_lock(&doled_client_list_mutex);

    struct doled_client_node *node;
    list_for_each_entry(node, &doled_client_list, list) {
        dev_info(&node->client->dev, "Changing brightness");
        char commands[] = {0x00, 0x81, doled_brightness};
        int res = i2c_master_send(node->client, commands, sizeof(commands));
        if (res < sizeof(commands)) {
            dev_warn(&node->client->dev, "Brightness command failed: %d", res);
        }
    }

    mutex_unlock(&doled_client_list_mutex);
    return 0;
}

/* Device matching */

/* The driver will be executed for devices with these names */
static const struct i2c_device_id doled_idtable[] = {
      { "doled", 0 }, // echo "doled 0x3C" | sudo tee /sys/bus/i2c/devices/i2c-1/new_device
      { } /* Sentinel */
};
MODULE_DEVICE_TABLE(i2c, doled_idtable);

// If i want to use device-tree
// static const struct of_device_id doled_of_match[] = {
//     { .compatible = "myvendor,oled" },
//     { }
// };
// MODULE_DEVICE_TABLE(i2c, doled_of_match)

// Otherwise, if I already know that there is an I2C device somewhere I can use this:
// i2c_new_client_device()
// it takes the first device found in the provided address range. If you want to skip to the nth use i2c_new_scanned_device() n times
// Unregister it with:
// i2c_unregister_device()


/* Device found/removed */

static int doled_probe(struct i2c_client *client){
    struct doled_data *data;
    const struct i2c_device_id *id;
    struct doled_client_node *node;
    
    id = i2c_match_id(doled_idtable, client);

    // allocate zeroed memory which tracks the lifetime of the device: when it is removed the memory is automatically freed
    data = devm_kzalloc(&client->dev, sizeof(*data), GFP_KERNEL); 
    if (!data) {
        return -ENOMEM;
    }

    node = devm_kzalloc(&client->dev, sizeof(*node), GFP_KERNEL);
    if (!node) {
        return -ENOMEM;
    }
    node->client = client;
    mutex_lock(&doled_client_list_mutex);
    list_add_tail(&node->list, &doled_client_list);
    mutex_unlock(&doled_client_list_mutex);

    data->pos_in_list = node;
    i2c_set_clientdata(client, data);


    dev_info(&client->dev, "Doled found at 0x%02x with id=%s\n", client->addr, id->name);

    test(client);

    return 0;
}

static void doled_remove(struct i2c_client *client){
    struct doled_data *data = i2c_get_clientdata(client);
    dev_info(&client->dev, "Removing doled. It had custom data: %p\n", data->pos_in_list);

    mutex_lock(&doled_client_list_mutex);
    list_del(&data->pos_in_list->list);
    mutex_unlock(&doled_client_list_mutex);
}

/* Driver definition */

static struct i2c_driver doled_driver = {
      .driver = {
              .name   = "doled", // Must have the same name as module otherwise won't be auto loaded
              //.of_match_table = doled_of_match, // If i want to use device-tree
      },

      .id_table       = doled_idtable,
      .probe          = doled_probe,
      .remove         = doled_remove,
};

/* Module init/exit */

static int __init doled_init(void)
{
    int ret;

    pr_info("%s: Hello\n", DRIVER_NAME);

    /* Register the driver */
    ret = i2c_add_driver(&doled_driver);
    if (ret) {
        pr_err("%s: Failed to register doled driver\n", DRIVER_NAME);
        return ret;
    }

    /* Use backlight subsistem to configure display brightness */
    struct backlight_properties backlight_props;
    memset(&backlight_props, 0, sizeof(backlight_props));
    backlight_props.type = BACKLIGHT_RAW;
    backlight_props.max_brightness = 255;
    backlight_props.brightness = doled_brightness;

    memset(&bl_ops, 0, sizeof(bl_ops));
    bl_ops.update_status = update_doled_brightness;

    bl_device = backlight_device_register("doled", NULL, NULL, &bl_ops, &backlight_props);
    if (IS_ERR(bl_device)) {
        pr_err("%s: Unable to register backlight device\n", DRIVER_NAME);
        return -1;
    }

    pr_info("%s: Module loaded successfully\n", DRIVER_NAME);
    return 0;
}

static void __exit doled_exit(void)
{
    pr_info("%s: Cleaning up module\n", DRIVER_NAME);
    backlight_device_unregister(bl_device);
    i2c_del_driver(&doled_driver);
}

module_init(doled_init);
module_exit(doled_exit);

MODULE_AUTHOR("Jelly");
MODULE_DESCRIPTION("Device driver for I2C oled screen");
MODULE_LICENSE("GPL");

