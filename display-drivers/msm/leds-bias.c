 /*
  * Copyright (C) 2021 Siliconmitus Inc.
  *
  * This program is free software: you can redistribute it and/or modify
  * it under the terms of the GNU General Public License version 2 as
  * published by the Free Software Foundation.
  *
  * This program is distributed in the hope that it will be useful,
  * but WITHOUT ANY WARRANTY; without even the implied warranty of
  * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  * GNU General Public License for more details.
  */
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/of_gpio.h>
#include <linux/of_irq.h>
#include <linux/gpio.h>
#include <linux/i2c.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/module.h>

#define OCP2131_Positive_Output	0X00
#define OCP2131_Negative_Output	0X01
#define OCP2131_Mtp_save	0x80
#define SET_VOLTAGE	0x11

#define OCP2131_INFO(fmt, args...) do { \
	printk(KERN_INFO "[BIAS/I]%s:"fmt"\n", __func__, ##args); \
} while (0)

#define OCP2131_ERROR(fmt, args...) do { \
	printk(KERN_ERR "[BIAS/E]%s:"fmt"\n", __func__, ##args); \
} while (0)

struct ocp2131 {
	struct device *dev;
	struct i2c_client *client;
	struct mutex i2c_rw_lock;
};
struct ocp2131 *ocp;
static int __ocp2131_read_reg(struct ocp2131 *ocp, u8 reg, u8 *data)
{
	s32 ret;

	ret = i2c_smbus_read_byte_data(ocp->client, reg);
	if (ret < 0) {
		OCP2131_ERROR("i2c read fail: can't read from reg 0x%02X\n", reg);
		pm_relax(ocp->dev);
		return ret;
	}
	*data = (u8)ret;
	return 0;
}

static int __ocp2131_write_reg(struct ocp2131 *ocp, int reg, u8 val)
{
	s32 ret;

	ret = i2c_smbus_write_byte_data(ocp->client, reg, val);
	if (ret < 0) {
		OCP2131_ERROR("i2c write fail: can't write 0x%02X to reg 0x%02X: %d\n", val, reg, ret);
		pm_relax(ocp->dev);
		return ret;
	}
	return 0;
}

static int ocp2131_write_reg(struct ocp2131 *ocp, u8 reg, u8 data)
{
	int ret;

	mutex_lock(&ocp->i2c_rw_lock);
	ret = __ocp2131_write_reg(ocp, reg, data);
	mutex_unlock(&ocp->i2c_rw_lock);
	if (ret)
		OCP2131_ERROR("Failed: reg=%02X, ret=%d\n", reg, ret);
	else
		OCP2131_INFO("data= %02X\n", data);
	return ret;
}

int i2c_write_bias_reg(u8 reg, u8 data)
{
	int ret;

	ret = ocp2131_write_reg(ocp, reg, data);
	return ret;
}

static int ocp2131_read_reg(struct ocp2131 *ocp, u8 reg, u8 *data)
{
	int ret;

	mutex_lock(&ocp->i2c_rw_lock);
	ret = __ocp2131_read_reg(ocp, reg, data);
	mutex_unlock(&ocp->i2c_rw_lock);
	if (ret)
		OCP2131_ERROR("Failed: reg=%02X, ret=%d\n", reg, ret);
	else
		OCP2131_INFO("reg= %02X\n", reg);
	return ret;
}

int i2c_read_bias_reg(u8 reg, u8 *data)
{
	int ret;

	ret = ocp2131_read_reg(ocp, reg, data);
return ret;
}

void ocp2131_write_read(void)
{
	OCP2131_INFO("Enter\n");
	ocp2131_write_reg(ocp, OCP2131_Positive_Output, SET_VOLTAGE);
	ocp2131_write_reg(ocp, OCP2131_Negative_Output, SET_VOLTAGE);
	ocp2131_write_reg(ocp, 0xFF, OCP2131_Mtp_save);
	OCP2131_INFO("Exit\n");
}
EXPORT_SYMBOL(ocp2131_write_read);

static int ocp2131_bias_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
	OCP2131_INFO("Enter\n");
	ocp = devm_kzalloc(&client->dev, sizeof(struct ocp2131), GFP_KERNEL);
	if (!ocp) {
		OCP2131_ERROR("ocp Out of memory\n");
		return -ENOMEM;
	}

	ocp->dev = &client->dev;
	ocp->client = client;
	i2c_set_clientdata(client, ocp);
	mutex_init(&ocp->i2c_rw_lock);
	// ocp2131_write_read();
	OCP2131_INFO("Exit\n");
	return 0;
}

static int ocp2131_bias_remove(struct i2c_client *client)
{
	struct ocp2131 *ocp = i2c_get_clientdata(client);

	mutex_destroy(&ocp->i2c_rw_lock);
	OCP2131_INFO("Enter ocp2131_bias_remove\n");
	return 0;
}

/*****************************************************************************
* i2c driver configuration
*****************************************************************************/
static const struct i2c_device_id ocp2131_bias_id[] = {
	{"ocp2131_bias", 0},
	{}
};

static const struct of_device_id ocp2131_bias_match_table[] = {
	{.compatible = "ti,ocp2131"},
	{},
};

MODULE_DEVICE_TABLE(of, ocp2131_bias_match_table);
MODULE_DEVICE_TABLE(i2c, ocp2131_bias_id);

static struct i2c_driver ocp2131_bias_driver = {
	.driver = {
		.name = "ocp2131_bias",
		.owner = THIS_MODULE,
		.of_match_table = ocp2131_bias_match_table,
	},
	.id_table = ocp2131_bias_id,
	.probe = ocp2131_bias_probe,
	.remove = ocp2131_bias_remove,
};
int lcd_bias_init(void)
{
    if (i2c_add_driver(&ocp2131_bias_driver)) {
        OCP2131_ERROR("Failed to register lcd_bias_platform_driver!\n");
        i2c_del_driver(&ocp2131_bias_driver);
        return -1;
    }
	OCP2131_INFO("lcd_bias_platform_driver registered successfully!\n");
    return 0;
}
EXPORT_SYMBOL(lcd_bias_init);
void lcd_bias_exit(void)
{
    i2c_del_driver(&ocp2131_bias_driver);
}
EXPORT_SYMBOL(lcd_bias_exit);
MODULE_DESCRIPTION("bias_ocp2131 driver");
MODULE_LICENSE("GPL");
