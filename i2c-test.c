#include "asm-generic/errno-base.h"
#include "linux/dev_printk.h"
#include "linux/device/devres.h"
#include "linux/mod_devicetable.h"
#include "linux/printk.h"

#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/of.h>

#define DRIVER_NAME "doled_driver"

struct doled_data {
    u32 custom_value;
};

// ====== Device matching ======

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

// ====== ======

static int doled_probe(struct i2c_client *client){
    struct doled_data *data;
    const struct i2c_device_id *id;
    
    id = i2c_match_id(doled_idtable, client);

    // allocate zeroed memory which tracks the lifetime of the device: when it is removed the memory is automatically freed
    data = devm_kzalloc(&client->dev, sizeof(*data), GFP_KERNEL); 
    if (!data) {
        return -ENOMEM;
    }

    data->custom_value = 42;
    i2c_set_clientdata(client, data);

    dev_info(&client->dev, "Doled found at 0x%02x with id=%s\n", client->addr, id->name);

    return 0;
}

static void doled_remove(struct i2c_client *client){
    struct doled_data *data = i2c_get_clientdata(client);
    dev_info(&client->dev, "Removing doled. It had custom data: %d\n", data->custom_value);
}


static struct i2c_driver doled_driver = {
      .driver = {
              .name   = "doled", // Must have the same name as module otherwise won't be auto loaded
              //.of_match_table = doled_of_match, // If i want to use device-tree
      },

      .id_table       = doled_idtable,
      .probe          = doled_probe,
      .remove         = doled_remove,
};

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

    pr_info("%s: Module loaded successfully\n", DRIVER_NAME);
    return 0;
}

static void __exit doled_exit(void)
{
    pr_info("%s: Cleaning up module\n", DRIVER_NAME);
    i2c_del_driver(&doled_driver);
}

module_init(doled_init);
module_exit(doled_exit);

MODULE_AUTHOR("Jelly");
MODULE_DESCRIPTION("Device driver for I2C oled screen");
MODULE_LICENSE("GPL");

