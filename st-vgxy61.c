// SPDX-License-Identifier: GPL-2.0
/*
 * Driver for VGxy61 global shutter sensor family
 *
 * Copyright (C) STMicroelectronics SA 2019
 * Authors: Mickael Guene <mickael.guene@st.com>
 *          for STMicroelectronics.
 *
 *
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regulator/consumer.h>
#include <media/v4l2-async.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-fwnode.h>
#include <media/v4l2-subdev.h>

#include <linux/version.h>

#define WRITE_MULTIPLE_CHUNK_MAX			16

#define DEVICE_MODEL_ID_REG				0x0000
#define VG5661_MODEL_ID					0x5661
#define VG5761_MODEL_ID					0x5761
#define VGX661_WIDTH					1464
#define VGX661_HEIGHT					1104
#define VGX761_WIDTH					1944
#define VGX761_HEIGHT					1204
#define VGX661_DEFAULT_MODE				1
#define VGX761_DEFAULT_MODE				1
#define DEVICE_REVISION					0x0002
#define DEVICE_FWPATCH_REVISION				0x0014
#define DEVICE_SYSTEM_FSM				0x0020
#define SENSOR_SW_STBY					0x03
#define SENSOR_STREAMING				0x04
#define DEVICE_NVM					0x0023
#define SENSOR_NVM_OK					0x04
#define DEVICE_THSENS1_TEMPERATURE			0x0044
#define DEVICE_STBY					0x0201
#define DEVICE_STREAMING				0x0202
#define DEVICE_EXT_CLOCK				0x0220
#define DEVICE_CLK_PLL_PREDIV				0x0224
#define DEVICE_CLK_SYS_PLL_MULT				0x0225
#define DEVICE_GPIO_0_CTRL				0x0236
#define DEVICE_GPIO_1_CTRL				0x0237
#define DEVICE_GPIO_2_CTRL				0x0238
#define DEVICE_GPIO_3_CTRL				0x0239
#define DEVICE_SIGNALS_POLARITY_CTRL			0x023b
#define DEVICE_LINE_LENGTH				0x0300
#define DEVICE_ORIENTATION				0x0302
#define DEVICE_VT_CTRL					0x0304
#define DEVICE_FORMAT_CTRL				0x0305
#define DEVICE_OIF_CTRL					0x0306
#define DEVICE_OIF_ROI0_CTRL				0x030a
#define DEVICE_ROI0_START_H				0x0400
#define DEVICE_ROI0_START_V				0x0402
#define DEVICE_ROI0_END_H				0x0404
#define DEVICE_ROI0_END_V				0x0406
#define DEVICE_PATGEN_CTRL				0x0440
#define DEVICE_FRAME_CONTENT_CTRL			0x0478
#define DEVICE_COARSE_EXPOSURE_LONG			0x0500
#define DEVICE_COARSE_EXPOSURE_SHORT			0x0504
#define DEVICE_ANALOG_GAIN				0x0508
#define DEVICE_DIGITAL_GAIN_LONG			0x050a
#define DEVICE_DIGITAL_GAIN_SHORT			0x0512
#define DEVICE_FRAME_LENGTH				0x051a
#define DEVICE_SIGNALS_CTRL				0x0522
#define DEVICE_STROBE_LONG_START_DELAY			0x0528
#define DEVICE_STROBE_LONG_END_DELAY			0x052a
#define DEVICE_STROBE_SHORT_START_DELAY			0x052c
#define DEVICE_STROBE_SHORT_END_DELAY			0x052e
#define DEVICE_READOUT_CTRL				0x0530
#define DEVICE_HDR_CTRL					0x0532
#define DEVICE_PATGEN_LONG_DATA_GR			0x092c
#define DEVICE_PATGEN_LONG_DATA_R			0x092e
#define DEVICE_PATGEN_LONG_DATA_B			0x0930
#define DEVICE_PATGEN_LONG_DATA_GB			0x0932
#define DEVICE_PATGEN_SHORT_DATA_GR			0x0950
#define DEVICE_PATGEN_SHORT_DATA_R			0x0952
#define DEVICE_PATGEN_SHORT_DATA_B			0x0954
#define DEVICE_PATGEN_SHORT_DATA_GB			0x0956
#define DEVICE_BYPASS_CTRL				0x0a60

#define V4L2_CID_PWL				(V4L2_CID_USER_BASE | 0x1003)
#define V4L2_CID_HDR				(V4L2_CID_USER_BASE | 0x1004)
#define V4L2_CID_GPIO0_MODE			(V4L2_CID_USER_BASE | 0x1010)
#define V4L2_CID_GPIO1_MODE			(V4L2_CID_USER_BASE | 0x1011)
#define V4L2_CID_GPIO2_MODE			(V4L2_CID_USER_BASE | 0x1012)
#define V4L2_CID_GPIO3_MODE			(V4L2_CID_USER_BASE | 0x1013)
#define V4L2_CID_GPIOS_POLARITY			(V4L2_CID_USER_BASE | 0x1018)
#define V4L2_CID_GPIOS_STROBE_LONG_START_DELAY	(V4L2_CID_USER_BASE | 0x1019)
#define V4L2_CID_GPIOS_STROBE_LONG_END_DELAY	(V4L2_CID_USER_BASE | 0x101a)
#define V4L2_CID_GPIOS_STROBE_SHORT_START_DELAY	(V4L2_CID_USER_BASE | 0x101b)
#define V4L2_CID_GPIOS_STROBE_SHORT_END_DELAY	(V4L2_CID_USER_BASE | 0x101c)
#define V4L2_CID_SLAVE				(V4L2_CID_USER_BASE | 0x101d)

#define V4L2_CID_TEMPERATURE			(V4L2_CID_USER_BASE | 0x1020)

#include "st-vgxy61_patch.c"

static const char * const vgxy61_test_pattern_menu[] = {
	"Disabled", "Solid", "Colorbar", "Gradbar",
	"Hgrey", "Vgrey", "Dgrey", "PN28",
};

static const char * const vgxy61_hdr_modes[] = {
	"hdr average",
	"hdr linearize",
	"hdr blend to add",
	"hdr substraction",
	"long only",
	"short only",
};

static const char * const vgxy61_gpios_modes[] = {
	"disabled",
	"strobe long",
	"strobe short",
	"strobe envelope",
};

/* regulator supplies */
static const char * const vgxy61_supply_name[] = {
	"VCORE",
	"VDDIO",
	"VANA",
	"AVDDRT"
};

static const s64 link_freq[] = {
	402000000ULL
};

#define VGXY61_NUM_SUPPLIES		ARRAY_SIZE(vgxy61_supply_name)
#define VGXY61_MODE_LAST		{0, 0, 0}
#define VGXY61_RATE_LAST		0

/* macro to convert index to 8.8 fixed point gain */
#define I2FP(i)				(u32)(8192.0 / (32 - (i)))
/* array of possibles analog gains in 8.8 fixed point */
static const u16 analog_gains[29] = {
	I2FP(0), I2FP(1), I2FP(2), I2FP(3),
	I2FP(4), I2FP(5), I2FP(6), I2FP(7),
	I2FP(8), I2FP(9), I2FP(10), I2FP(11),
	I2FP(12), I2FP(13), I2FP(14), I2FP(15),
	I2FP(16), I2FP(17), I2FP(18), I2FP(19),
	I2FP(20), I2FP(21), I2FP(22), I2FP(23),
	I2FP(24), I2FP(25), I2FP(26), I2FP(27),
	I2FP(28)
};

struct vgxy61_mode_info {
	u32 width;
	u32 height;
	int bin_mode;
};

static const u32 vgxy61_supported_codes[] = {
	MEDIA_BUS_FMT_SGBRG8_1X8,
	MEDIA_BUS_FMT_SGBRG10_1X10,
	MEDIA_BUS_FMT_SGBRG12_1X12,
	MEDIA_BUS_FMT_SGBRG14_1X14,
	MEDIA_BUS_FMT_SGBRG16_1X16
};

const int vgx661_sensor_frame_rates[] = { 75, 60, 30, 15, 10, 5, 2,
					VGXY61_RATE_LAST};
const int vgx761_sensor_frame_rates[] = { 60, 30, 15, 10, 5, 2,
					VGXY61_RATE_LAST};

static const struct vgxy61_mode_info vgx661_mode_data[] = {
	{1464, 1104, 0},
	{1280, 720, 0},
	{640, 480, 1},
	{320, 240, 2},
	VGXY61_MODE_LAST
};

static const struct vgxy61_mode_info vgx761_mode_data[] = {
	{1944, 1204, 0},
	{1920, 1080, 0},
	{1464, 1104, 0},
	{1280, 720, 0},
	{640, 480, 1},
	{320, 240, 2},
	VGXY61_MODE_LAST
};

struct vgxy61_dev {
	struct i2c_client *i2c_client;
	struct v4l2_subdev sd;
	struct media_pad pad;
	struct regulator_bulk_data supplies[VGXY61_NUM_SUPPLIES];
	struct gpio_desc *reset_gpio;
	struct clk *xclk;
	u32 clk_freq;
	int sensor_width;
	int sensor_height;
	u16 oif_ctrl;
	int nb_of_lane;
	int data_rate_in_mbps;
	int pclk;
	bool (*is_expo_valid)(int frame_length, int long_line_nb,
			      int short_line_nb);
	u16 line_length;
	/* lock to protect all members below */
	struct mutex lock;
	struct v4l2_ctrl_handler ctrl_handler;
	bool streaming;
	struct v4l2_mbus_framefmt fmt;
	const struct vgxy61_mode_info *sensor_modes;
	const struct vgxy61_mode_info *current_mode;
	const int *sensor_rates;
	struct v4l2_fract frame_interval;
	bool hflip;
	bool vflip;
	int expo_ms;
};

static u8 get_bpp_by_code(__u32 code)
{
	switch (code) {
	case MEDIA_BUS_FMT_SGBRG8_1X8:
		return 8;
	case MEDIA_BUS_FMT_SGBRG10_1X10:
		return 10;
	case MEDIA_BUS_FMT_SGBRG12_1X12:
		return 12;
	case MEDIA_BUS_FMT_SGBRG14_1X14:
		return 14;
	case MEDIA_BUS_FMT_SGBRG16_1X16:
		return 16;
	}

	WARN(1, "Unsupported code %d. default to 8 bpp", code);

	return 8;
}

static u8 get_data_type_by_code(__u32 code)
{
	switch (code) {
	case MEDIA_BUS_FMT_SGBRG8_1X8:
		return 0x2a;
	case MEDIA_BUS_FMT_SGBRG10_1X10:
		return 0x2b;
	case MEDIA_BUS_FMT_SGBRG12_1X12:
		return 0x2c;
	case MEDIA_BUS_FMT_SGBRG14_1X14:
		return 0x2d;
	case MEDIA_BUS_FMT_SGBRG16_1X16:
		return 0x2e;
	}

	WARN(1, "Unsupported code %d. default to 0x2a data type", code);

	return 0x2a;
}

static void compute_pll_parameters_by_freq(u32 freq, unsigned int *prediv,
					   unsigned int *mult)
{
	const unsigned int predivs[] = {1, 2, 4};
	int i;

	/*
	 * freq range is [6Mhz-27Mhz] already checked.
	 * output of divider should be in [6Mhz-12Mhz[.
	 */
	for (i = 0; i < ARRAY_SIZE(predivs); i++) {
		*prediv = predivs[i];
		if (freq / *prediv < 12000000)
			break;
	}
	BUG_ON(i == ARRAY_SIZE(predivs));

	/*
	 * target freq is 804Mhz. Don't change this as it will impact image
	 * quality.
	 */
	*mult = (804000000U * (*prediv) + freq / 2) / freq;
}

static bool is_expo_valid_vgx661(int frame_length, int long_line_nb,
				int short_line_nb)
{
	int min_frame_length = max(1131, long_line_nb) +
			       max(15, short_line_nb) + 66;

	return frame_length >= min_frame_length;
}

static bool is_expo_valid_vgx761(int frame_length, int long_line_nb,
				int short_line_nb)
{
	int min_frame_length = max(1228, long_line_nb) +
			       max(19, short_line_nb) + 66;

	return frame_length >= min_frame_length;
}

static bool is_expo_valid(struct vgxy61_dev *sensor, int frame_length,
			  int long_line_nb, int short_line_nb, int *expo_ms)
{
	if (sensor->is_expo_valid(frame_length, long_line_nb, short_line_nb))
		return true;
	*expo_ms = *expo_ms - 1;

	return false;
}

static s32 get_pixel_rate(struct vgxy61_dev *sensor)
{
	return div64_u64((u64)sensor->data_rate_in_mbps * sensor->nb_of_lane,
			 get_bpp_by_code(sensor->fmt.code));
}

static inline struct vgxy61_dev *to_vgxy61_dev(struct v4l2_subdev *sd)
{
	return container_of(sd, struct vgxy61_dev, sd);
}

static inline struct v4l2_subdev *ctrl_to_sd(struct v4l2_ctrl *ctrl)
{
	return &container_of(ctrl->handler, struct vgxy61_dev,
		ctrl_handler)->sd;
}

static int get_chunk_size(struct vgxy61_dev *sensor)
{
	int max_write_len = WRITE_MULTIPLE_CHUNK_MAX;
	struct i2c_adapter *adapter = sensor->i2c_client->adapter;

	if (adapter->quirks && adapter->quirks->max_write_len)
		max_write_len = adapter->quirks->max_write_len - 2;

	max_write_len = min(max_write_len, WRITE_MULTIPLE_CHUNK_MAX);

	return max(max_write_len, 1);
}

static int vgxy61_read_reg(struct vgxy61_dev *sensor, u16 reg, u8 *val)
{
	struct i2c_client *client = sensor->i2c_client;
	struct i2c_msg msg[2];
	u8 buf[2];
	int ret;

	buf[0] = reg >> 8;
	buf[1] = reg & 0xff;

	msg[0].addr = client->addr;
	msg[0].flags = client->flags;
	msg[0].buf = buf;
	msg[0].len = sizeof(buf);

	msg[1].addr = client->addr;
	msg[1].flags = client->flags | I2C_M_RD;
	msg[1].buf = val;
	msg[1].len = 1;

	ret = i2c_transfer(client->adapter, msg, 2);
	if (ret < 0) {
		dev_dbg(&client->dev, "%s: %x i2c_transfer, reg: %x => %d\n",
			__func__, client->addr, reg, ret);
		return ret;
	}

	return 0;
}

static int vgxy61_read_reg16(struct vgxy61_dev *sensor, u16 reg, u16 *val)
{
	u8 hi, lo;
	int ret;

	ret = vgxy61_read_reg(sensor, reg, &lo);
	if (ret)
		return ret;
	ret = vgxy61_read_reg(sensor, reg + 1, &hi);
	if (ret)
		return ret;
	*val = ((u16)hi << 8) | (u16)lo;

	return 0;
}

static int vgxy61_write_reg(struct vgxy61_dev *sensor, u16 reg, u8 val)
{
	struct i2c_client *client = sensor->i2c_client;
	struct i2c_msg msg;
	u8 buf[3];
	int ret;

	buf[0] = reg >> 8;
	buf[1] = reg & 0xff;
	buf[2] = val;

	msg.addr = client->addr;
	msg.flags = client->flags;
	msg.buf = buf;
	msg.len = sizeof(buf);

	ret = i2c_transfer(client->adapter, &msg, 1);
	if (ret < 0) {
		dev_dbg(&client->dev, "%s: i2c_transfer, reg: %x => %d\n",
			__func__, reg, ret);
		return ret;
	}

	return 0;
}

static int vgxy61_write_reg16(struct vgxy61_dev *sensor, u16 reg, u16 val)
{
	int ret;

	ret = vgxy61_write_reg(sensor, reg, val & 0xff);
	if (ret)
		return ret;

	return vgxy61_write_reg(sensor, reg + 1, val >> 8);
}

static int vgxy61_write_reg32(struct vgxy61_dev *sensor, u16 reg, u32 val)
{
	int ret;

	ret = vgxy61_write_reg16(sensor, reg, val & 0xffff);
	if (ret)
		return ret;

	return vgxy61_write_reg16(sensor, reg + 2, val >> 16);
}

static int vgxy61_write_multiple(struct vgxy61_dev *sensor, u16 reg,
				 const u8 *data, int len)
{
	struct i2c_client *client = sensor->i2c_client;
	struct i2c_msg msg;
	u8 buf[WRITE_MULTIPLE_CHUNK_MAX + 2];
	int i;
	int ret;

	if (len > WRITE_MULTIPLE_CHUNK_MAX)
		return -EINVAL;
	buf[0] = reg >> 8;
	buf[1] = reg & 0xff;
	for (i = 0; i < len; i++)
		buf[i + 2] = data[i];

	msg.addr = client->addr;
	msg.flags = client->flags;
	msg.buf = buf;
	msg.len = len + 2;

	ret = i2c_transfer(client->adapter, &msg, 1);
	if (ret < 0) {
		dev_dbg(&client->dev, "%s: i2c_transfer, reg: %x => %d\n",
			__func__, reg, ret);
		return ret;
	}

	return 0;
}

static int vgxy61_write_array(struct vgxy61_dev *sensor, u16 reg, int nb,
			      const u8 *array)
{
	const int chunk_size = get_chunk_size(sensor);
	int ret;
	int sz;

	while (nb) {
		sz = min(nb, chunk_size);
		ret = vgxy61_write_multiple(sensor, reg, array, sz);
		if (ret < 0)
			return ret;
		nb -= sz;
		reg += sz;
		array += sz;
	}

	return 0;
}

static int vgxy61_poll_reg(struct vgxy61_dev *sensor, u16 reg, u8 poll_val)
{
	struct i2c_client *client = sensor->i2c_client;
	const int loop_delay_ms = 10;
	const int timeout_ms = 500;
	int loop_nb = timeout_ms / loop_delay_ms;
	u8 val;
	int ret;

	while (--loop_nb) {
		ret = vgxy61_read_reg(sensor, reg, &val);
		if (ret)
			return ret;
		dev_dbg(&client->dev,  "%s: got %d / waiting %d => ret = %d",
			__func__, val, poll_val, ret);
		if (val == poll_val)
			break;
		msleep(loop_delay_ms);
	}
	if (!loop_nb)
		return -ETIMEDOUT;

	return ret;
}

static int vgxy61_wait_state(struct vgxy61_dev *sensor, int state)
{
	return vgxy61_poll_reg(sensor, DEVICE_SYSTEM_FSM, state);
}

static int vgxy61_check_bw(struct vgxy61_dev *sensor)
{
	struct i2c_client *client = sensor->i2c_client;
	const int sot_cost = 1056;
	int binning_scale = 1 << sensor->current_mode->bin_mode;
	int bpp = get_bpp_by_code(sensor->fmt.code);
	int max_bit_per_line;
	int bit_per_line;
	u64 line_rate;

	line_rate = sensor->nb_of_lane * (u64)sensor->data_rate_in_mbps *
		    sensor->line_length;
	max_bit_per_line = div64_u64(line_rate, sensor->pclk) - sot_cost;
	bit_per_line = (bpp * sensor->current_mode->width) / binning_scale;

	dev_dbg(&client->dev, "max_bit_per_line = %d\n", max_bit_per_line);
	dev_dbg(&client->dev, "required bit_per_line = %d\n", bit_per_line);

	return bit_per_line > max_bit_per_line ? -EINVAL : 0;
}

static int apply_exposure(struct vgxy61_dev *sensor)
{
	struct i2c_client *client = sensor->i2c_client;
	u16 frame_length;
	int line_duration_ns;
	int long_expo_line_nb;
	int short_expo_line_nb;
	int ret;
	int expo_ms = sensor->expo_ms;

	dev_dbg(&client->dev, "%s request expo %d ms", __func__, expo_ms);
	ret = vgxy61_read_reg16(sensor, DEVICE_FRAME_LENGTH, &frame_length);
	if (ret)
		return ret;
	line_duration_ns = div64_u64((u64)sensor->line_length * 1000000000,
				     sensor->pclk);

	/*
	 * compute long and short exposure int line number and validate against
	 * sensor constraints.
	 */
	do {
		/* compute long exposure in line nb */
		long_expo_line_nb = (expo_ms * 1000000 + line_duration_ns / 2) /
				    line_duration_ns;
		long_expo_line_nb = max(10, long_expo_line_nb);
		long_expo_line_nb = min_t(int, frame_length, long_expo_line_nb);

		/* compute short exposure in line nb */
		/* we use a constant ratio of 10 */
		short_expo_line_nb = (long_expo_line_nb + 5) / 10;
	} while (!is_expo_valid(sensor, frame_length, long_expo_line_nb,
		 short_expo_line_nb, &expo_ms));

	/*
	 * applied compute values. We first set expo to zero to avoid forbidden
	 * parameters couple.
	 */
	ret = vgxy61_write_reg16(sensor, DEVICE_COARSE_EXPOSURE_SHORT, 0);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_COARSE_EXPOSURE_LONG,
				 long_expo_line_nb);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_COARSE_EXPOSURE_SHORT,
				 short_expo_line_nb);
	if (ret)
		return ret;

	dev_dbg(&client->dev, "%s applied expo %d ms", __func__, expo_ms);
	sensor->expo_ms = expo_ms;

	return 0;
}

static int set_frame_rate(struct vgxy61_dev *sensor)
{
	u16 frame_length;

	frame_length = sensor->pclk /
		(sensor->line_length * sensor->frame_interval.denominator);

	return vgxy61_write_reg16(sensor, DEVICE_FRAME_LENGTH, frame_length);
}

static int vgxy61_get_regulators(struct vgxy61_dev *sensor)
{
	int i;

	for (i = 0; i < VGXY61_NUM_SUPPLIES; i++)
		sensor->supplies[i].supply = vgxy61_supply_name[i];

	return devm_regulator_bulk_get(&sensor->i2c_client->dev,
				       VGXY61_NUM_SUPPLIES,
				       sensor->supplies);
}

static void vgxy61_apply_reset(struct vgxy61_dev *sensor)
{
	struct i2c_client *client = sensor->i2c_client;

	dev_dbg(&client->dev, "%s", __func__);
	gpiod_set_value_cansleep(sensor->reset_gpio, 0);
	usleep_range(5000, 10000);
	gpiod_set_value_cansleep(sensor->reset_gpio, 1);
	usleep_range(5000, 10000);
	gpiod_set_value_cansleep(sensor->reset_gpio, 0);
	usleep_range(40000, 100000);
}

static int vgxy61_try_fmt_internal(struct v4l2_subdev *sd,
				   struct v4l2_mbus_framefmt *fmt,
				   const struct vgxy61_mode_info **new_mode)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	const struct vgxy61_mode_info *mode = sensor->sensor_modes;
	unsigned int index;

	/* select code */
	for (index = 0; index < ARRAY_SIZE(vgxy61_supported_codes); index++) {
		if (vgxy61_supported_codes[index] == fmt->code)
			break;
	}
	if (index == ARRAY_SIZE(vgxy61_supported_codes))
		index = 0;

	/* select size */
	do {
		if (mode->width <= fmt->width && mode->height <= fmt->height)
			break;
	} while ((++mode)->width);
	if (!mode->width)
		mode--;

	*new_mode = mode;
	fmt->code = vgxy61_supported_codes[index];
	fmt->width = mode->width;
	fmt->height = mode->height;
	fmt->colorspace = V4L2_COLORSPACE_SRGB;
	fmt->field = V4L2_FIELD_NONE;

	return 0;
}

static int vgxy61_stream_enable(struct vgxy61_dev *sensor)
{
	int center_x = sensor->sensor_width / 2;
	int center_y = sensor->sensor_height / 2;
	int scale = 1 << sensor->current_mode->bin_mode;
	int width = sensor->current_mode->width * scale;
	int height = sensor->current_mode->height * scale;
	int ret;

	ret = vgxy61_check_bw(sensor);
	if (ret)
		return ret;

	/* configure output mode */
	ret = vgxy61_write_reg(sensor, DEVICE_FORMAT_CTRL,
			       get_bpp_by_code(sensor->fmt.code));
	if (ret)
		return ret;
	ret = vgxy61_write_reg(sensor, DEVICE_OIF_ROI0_CTRL,
			       get_data_type_by_code(sensor->fmt.code));
	if (ret)
		return ret;

	/* configure size and bin mode */
	ret = vgxy61_write_reg(sensor, DEVICE_READOUT_CTRL,
			       sensor->current_mode->bin_mode);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_ROI0_START_H,
				 center_x - width / 2);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_ROI0_END_H,
				 center_x + width / 2 - 1);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_ROI0_START_V,
				 center_y - height / 2);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_ROI0_END_V,
				 center_y + height / 2 - 1);
	if (ret)
		return ret;

	/* configure frame rate */
	ret = set_frame_rate(sensor);
	if (ret)
		return ret;

	/* configure exposure */
	ret = apply_exposure(sensor);
	if (ret)
		return ret;

	/* start streaming */
	ret = vgxy61_write_reg(sensor, DEVICE_STREAMING, 2);
	if (ret)
		return ret;

	ret = vgxy61_poll_reg(sensor, DEVICE_STREAMING, 0);
	if (ret)
		return ret;

	ret = vgxy61_wait_state(sensor, SENSOR_STREAMING);
	if (ret)
		return ret;

	return 0;
}

static int vgxy61_stream_disable(struct vgxy61_dev *sensor)
{
	int ret;

	ret = vgxy61_write_reg(sensor, DEVICE_STREAMING, 1);
	if (ret)
		return ret;

	ret = vgxy61_poll_reg(sensor, DEVICE_STREAMING, 0);
	if (ret)
		return ret;

	ret = vgxy61_wait_state(sensor, SENSOR_SW_STBY);
	if (ret)
		return ret;

	return 0;
}

static int vgxy61_s_stream(struct v4l2_subdev *sd, int enable)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	struct i2c_client *client = sensor->i2c_client;
	int ret = 0;

	mutex_lock(&sensor->lock);
	dev_dbg(&client->dev, "%s : requested %d / current = %d", __func__,
		   enable, sensor->streaming);
	if (sensor->streaming == enable)
		goto out;

	ret = enable ? vgxy61_stream_enable(sensor) :
		       vgxy61_stream_disable(sensor);
	if (!ret)
		sensor->streaming = enable;

out:
	dev_dbg(&client->dev, "%s current now = %d / %d", __func__,
		   sensor->streaming, ret);
	mutex_unlock(&sensor->lock);

	return ret;
}

static int vgxy61_g_frame_interval(struct v4l2_subdev *sd,
				   struct v4l2_subdev_frame_interval *fi)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);

	mutex_lock(&sensor->lock);
	fi->interval = sensor->frame_interval;
	mutex_unlock(&sensor->lock);

	return 0;
}

static int vgxy61_s_frame_interval(struct v4l2_subdev *sd,
				   struct v4l2_subdev_frame_interval *fi)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	struct i2c_client *client = sensor->i2c_client;
	u64 req_int, err, min_err = ~0ULL;
	u64 test_int;
	int i = 0;
	int ret;

	if (fi->pad != 0)
		return -EINVAL;

	if (fi->interval.denominator == 0)
		return -EINVAL;

	mutex_lock(&sensor->lock);

	if (sensor->streaming) {
		ret = -EBUSY;
		goto out;
	}

	dev_dbg(&client->dev, "%s request %d/%d\n", __func__,
		fi->interval.numerator, fi->interval.denominator);
	/* find nearest period */
	req_int = div64_u64((u64)(fi->interval.numerator * 10000),
			    fi->interval.denominator);
	while (sensor->sensor_rates[i]) {
		test_int = div64_u64((u64)10000, sensor->sensor_rates[i]);
		err = abs(test_int - req_int);
		if (err < min_err) {
			fi->interval.numerator = 1;
			fi->interval.denominator = sensor->sensor_rates[i];
			min_err = err;
		}
		i++;
	}
	sensor->frame_interval = fi->interval;
	dev_dbg(&client->dev, "%s set     %d/%d\n", __func__,
		fi->interval.numerator, fi->interval.denominator);

	ret = 0;
out:
	mutex_unlock(&sensor->lock);

	return ret;
}

static int vgxy61_enum_mbus_code(struct v4l2_subdev *sd,
#if KERNEL_VERSION(5, 14, 0) > LINUX_VERSION_CODE
				 struct v4l2_subdev_pad_config *cfg,
#else
				 struct v4l2_subdev_state *sd_state,
#endif
				 struct v4l2_subdev_mbus_code_enum *code)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	struct i2c_client *client = sensor->i2c_client;

	dev_dbg(&client->dev, "%s probe index %d", __func__, code->index);
	if (code->index >= ARRAY_SIZE(vgxy61_supported_codes))
		return -EINVAL;

	code->code = vgxy61_supported_codes[code->index];

	return 0;
}

static int vgxy61_get_fmt(struct v4l2_subdev *sd,
#if KERNEL_VERSION(5, 14, 0) > LINUX_VERSION_CODE
			  struct v4l2_subdev_pad_config *cfg,
#else
			  struct v4l2_subdev_state *sd_state,
#endif
			  struct v4l2_subdev_format *format)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	struct i2c_client *client = sensor->i2c_client;
	struct v4l2_mbus_framefmt *fmt;

	dev_dbg(&client->dev, "%s probe %d", __func__, format->pad);
	if (format->pad != 0)
		return -EINVAL;

	mutex_lock(&sensor->lock);

	if (format->which == V4L2_SUBDEV_FORMAT_TRY)
#if KERNEL_VERSION(5, 14, 0) > LINUX_VERSION_CODE
		fmt = v4l2_subdev_get_try_format(&sensor->sd, cfg,
#else
		fmt = v4l2_subdev_get_try_format(&sensor->sd, sd_state,
#endif
						 format->pad);
	else
		fmt = &sensor->fmt;

	format->format = *fmt;

	mutex_unlock(&sensor->lock);

	return 0;
}

static int vgxy61_set_fmt(struct v4l2_subdev *sd,
#if KERNEL_VERSION(5, 14, 0) > LINUX_VERSION_CODE
			  struct v4l2_subdev_pad_config *cfg,
#else
			  struct v4l2_subdev_state *sd_state,
#endif
			  struct v4l2_subdev_format *format)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	struct i2c_client *client = sensor->i2c_client;
	const struct vgxy61_mode_info *new_mode;
	struct v4l2_mbus_framefmt *fmt;
	int ret;

	if (format->pad != 0)
		return -EINVAL;

	dev_dbg(&client->dev, "%s %dx%d", __func__, format->format.width,
		format->format.height);

	mutex_lock(&sensor->lock);

	if (sensor->streaming) {
		ret = -EBUSY;
		goto out;
	}

	/* find best format */
	ret = vgxy61_try_fmt_internal(sd, &format->format, &new_mode);
	if (ret)
		goto out;

	if (format->which == V4L2_SUBDEV_FORMAT_TRY) {
#if KERNEL_VERSION(5, 14, 0) > LINUX_VERSION_CODE
		fmt = v4l2_subdev_get_try_format(sd, cfg, 0);
#else
		fmt = v4l2_subdev_get_try_format(sd, sd_state, 0);
#endif
	} else {
		fmt = &sensor->fmt;
		sensor->current_mode = new_mode;
	}
	*fmt = format->format;

out:
	mutex_unlock(&sensor->lock);

	return ret;
}

static int vgxy61_cal_nb_modes(const struct vgxy61_mode_info *modes)
{
	const struct vgxy61_mode_info *curr = modes;
	int nb_modes = 0;

	while ((curr++)->width)
		nb_modes++;

	return nb_modes;
}

static int vgxy61_enum_frame_size(struct v4l2_subdev *sd,
#if KERNEL_VERSION(5, 14, 0) > LINUX_VERSION_CODE
				  struct v4l2_subdev_pad_config *cfg,
#else
				  struct v4l2_subdev_state *sd_state,
#endif
				  struct v4l2_subdev_frame_size_enum *fse)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	struct i2c_client *client = sensor->i2c_client;
	int nb_modes = vgxy61_cal_nb_modes(sensor->sensor_modes);

	dev_dbg(&client->dev, "%s for index %d", __func__, fse->index);
	if (fse->pad != 0)
		return -EINVAL;
	if (fse->index >= nb_modes)
		return -EINVAL;

	fse->min_width = sensor->sensor_modes[fse->index].width;
	fse->max_width = fse->min_width;
	fse->min_height = sensor->sensor_modes[fse->index].height;
	fse->max_height = fse->min_height;

	return 0;
}

static int vgxy61_cal_nb_rates(const int *rates)
{
	int nb_rates = 0;

	while (*rates++)
		nb_rates++;

	return nb_rates;
}

static int vgxy61_enum_frame_interval(struct v4l2_subdev *sd,
#if KERNEL_VERSION(5, 14, 0) > LINUX_VERSION_CODE
				      struct v4l2_subdev_pad_config *cfg,
#else
				      struct v4l2_subdev_state *sd_state,
#endif
				      struct v4l2_subdev_frame_interval_enum
				      *fie)
{
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	const struct vgxy61_mode_info *mode = sensor->sensor_modes;
	int nb_rates = vgxy61_cal_nb_rates(sensor->sensor_rates);

	if (fie->pad != 0)
		return -EINVAL;
	if (fie->index >= nb_rates)
		return -EINVAL;
	do {
		if (mode->width == fie->width && mode->height == fie->height)
			break;
	} while ((++mode)->width);
	if (!mode->width)
		return -EINVAL;

	fie->interval.numerator = 1;
	fie->interval.denominator = sensor->sensor_rates[fie->index];

	return 0;
}

static int vgxy61_update_gains(struct vgxy61_dev *sensor, u32 target)
{
	struct i2c_client *client = sensor->i2c_client;
	unsigned int idx;
	u16 digital_gain;
	int ret;

	/* find smallest analog gains which is above or equal to target gain */
	for (idx = 0; idx < ARRAY_SIZE(analog_gains); idx++) {
		if (analog_gains[idx] >= target)
			break;
	}
	if (idx == ARRAY_SIZE(analog_gains))
		idx--;

	/* adjust gigital gain to match target gain */
	digital_gain = (target * 256 + analog_gains[idx] / 2) /
		       analog_gains[idx];

	/* applied gains */
	ret = vgxy61_write_reg(sensor, DEVICE_ANALOG_GAIN, idx);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_DIGITAL_GAIN_LONG,
				 digital_gain);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_DIGITAL_GAIN_SHORT,
				 digital_gain);
	if (ret)
		return ret;

	dev_dbg(&client->dev, "Target gain  is 0x%04x", target);
	dev_dbg(&client->dev, "      analog is 0x%04x", analog_gains[idx]);
	dev_dbg(&client->dev, "     digital is 0x%04x", digital_gain);
	dev_dbg(&client->dev, "Applied gain is 0x%04x",
		   (analog_gains[idx] * digital_gain) / 256);

	return 0;
}

static int vgxy61_update_patgen(struct vgxy61_dev *sensor, u32 index)
{
	u32 pattern = index <= 3 ? index : index + 12;
	u32 reg;

	reg = (pattern << 18) | (pattern << 4);
	if (index)
		reg |= (1 << 16) | 1;
	return vgxy61_write_reg32(sensor, DEVICE_PATGEN_CTRL, reg);
}

static int vgxy61_update_hdr(struct vgxy61_dev *sensor, u32 index)
{
	const u8 index2reg[] = {0x0, 0x1, 0x2, 0x4, 0xa, 0xb};

	return vgxy61_write_reg(sensor, DEVICE_HDR_CTRL, index2reg[index]);
}

static int vgxy61_update_gpiox_strobe_mode(struct vgxy61_dev *sensor, u32 mode,
					   int idx)
{
	u16 reg;
	int ret;

	ret = vgxy61_read_reg16(sensor, DEVICE_SIGNALS_CTRL, &reg);
	if (ret)
		return ret;
	reg &= ~(0xf << (idx * 4));
	reg |= mode << (idx * 4);

	return vgxy61_write_reg16(sensor, DEVICE_SIGNALS_CTRL, reg);
}

static int vgxy61_update_gpios_strobe_polarity(struct vgxy61_dev *sensor,
					       int polarity)
{
	int ret;

	if (sensor->streaming)
		return -EBUSY;

	ret = vgxy61_write_reg(sensor, DEVICE_GPIO_0_CTRL, polarity << 1);
	if (ret)
		return ret;
	ret = vgxy61_write_reg(sensor, DEVICE_GPIO_1_CTRL, polarity << 1);
	if (ret)
		return ret;
	ret = vgxy61_write_reg(sensor, DEVICE_GPIO_2_CTRL, polarity << 1);
	if (ret)
		return ret;
	ret = vgxy61_write_reg(sensor, DEVICE_GPIO_3_CTRL, polarity << 1);
	if (ret)
		return ret;
	return vgxy61_write_reg(sensor, DEVICE_SIGNALS_POLARITY_CTRL, polarity);
}

static int vgxy61_set_exposure(struct vgxy61_dev *sensor, int expo_ms)
{
	sensor->expo_ms = expo_ms;
	if (sensor->streaming)
		return apply_exposure(sensor);

	return 0;
}

static int vgxy61_get_temp_stream_enable(struct vgxy61_dev *sensor, int *temp)
{
	int ret;
	u16 temperature;

	ret = vgxy61_read_reg16(sensor, DEVICE_THSENS1_TEMPERATURE, &temperature);
	if (ret)
		return ret;

	/* temperature is expressed in Kelvin in Q10.2 fixed point format*/
	temperature = temperature & 0x0fff;
	temperature = DIV_ROUND_CLOSEST(temperature, 4);
	temperature = temperature - 273;

	*temp = temperature;

	return 0;
}

static int vgxy61_get_temp_stream_disable(struct vgxy61_dev *sensor, int *temp)
{
	int ret;

	/* request temperature read */
	ret = vgxy61_write_reg(sensor, DEVICE_STBY, 4);
	if (ret)
		return ret;
	ret = vgxy61_poll_reg(sensor, DEVICE_STBY, 0);
	if (ret)
		return ret;

	return vgxy61_get_temp_stream_enable(sensor, temp);
}

static int vgxy61_get_temp(struct vgxy61_dev *sensor, int *temp)
{
	*temp = 0;
	if (sensor->streaming)
		return vgxy61_get_temp_stream_enable(sensor, temp);
	else
		return vgxy61_get_temp_stream_disable(sensor, temp);
}

static int vgxy61_s_ctrl(struct v4l2_ctrl *ctrl)
{
	struct v4l2_subdev *sd = ctrl_to_sd(ctrl);
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	int ret;

	switch (ctrl->id) {
	case V4L2_CID_EXPOSURE:
		ret = vgxy61_set_exposure(sensor, ctrl->val);
		ctrl->val = sensor->expo_ms;
		break;
	case V4L2_CID_GAIN:
		ret = vgxy61_update_gains(sensor, ctrl->val);
		break;
	case V4L2_CID_VFLIP:
	case V4L2_CID_HFLIP:
		if (sensor->streaming) {
			ret = -EBUSY;
			break;
		}
		if (ctrl->id == V4L2_CID_VFLIP)
			sensor->vflip = ctrl->val;
		if (ctrl->id == V4L2_CID_HFLIP)
			sensor->hflip = ctrl->val;
		ret = vgxy61_write_reg(sensor, DEVICE_ORIENTATION,
				       sensor->hflip | (sensor->vflip << 1));
		break;
	case V4L2_CID_SLAVE:
		if (sensor->streaming) {
			ret = -EBUSY;
			break;
		}
		ret = vgxy61_write_reg(sensor, DEVICE_VT_CTRL, ctrl->val);
		break;
	case V4L2_CID_PWL:
		ret = vgxy61_write_reg(sensor, DEVICE_FRAME_CONTENT_CTRL,
				       ctrl->val);
		break;
	case V4L2_CID_TEST_PATTERN:
		ret = vgxy61_update_patgen(sensor, ctrl->val);
		break;
	case V4L2_CID_HDR:
		ret = vgxy61_update_hdr(sensor, ctrl->val);
		break;
	case V4L2_CID_GPIO0_MODE:
	case V4L2_CID_GPIO1_MODE:
	case V4L2_CID_GPIO2_MODE:
	case V4L2_CID_GPIO3_MODE:
		ret = vgxy61_update_gpiox_strobe_mode(sensor, ctrl->val,
			ctrl->id - V4L2_CID_GPIO0_MODE);
		break;
	case V4L2_CID_GPIOS_POLARITY:
		ret = vgxy61_update_gpios_strobe_polarity(sensor, ctrl->val);
		break;
	case V4L2_CID_GPIOS_STROBE_LONG_START_DELAY:
		ret = vgxy61_write_reg(sensor, DEVICE_STROBE_LONG_START_DELAY,
				       ctrl->val);
		break;
	case V4L2_CID_GPIOS_STROBE_LONG_END_DELAY:
		ret = vgxy61_write_reg(sensor, DEVICE_STROBE_LONG_END_DELAY,
				       ctrl->val);
		break;
	case V4L2_CID_GPIOS_STROBE_SHORT_START_DELAY:
		ret = vgxy61_write_reg(sensor, DEVICE_STROBE_SHORT_START_DELAY,
				       ctrl->val);
		break;
	case V4L2_CID_GPIOS_STROBE_SHORT_END_DELAY:
		ret = vgxy61_write_reg(sensor, DEVICE_STROBE_SHORT_END_DELAY,
				       ctrl->val);
		break;
	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}

static int vgxy61_g_volatile_ctrl(struct v4l2_ctrl *ctrl)
{
	struct v4l2_subdev *sd = ctrl_to_sd(ctrl);
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);
	int temperature;
	int ret;

	switch (ctrl->id) {
	case V4L2_CID_PIXEL_RATE:
		ret = __v4l2_ctrl_s_ctrl_int64(ctrl, get_pixel_rate(sensor));
		break;
	case V4L2_CID_TEMPERATURE:
		ret = vgxy61_get_temp(sensor, &temperature);
		if (ret)
			break;
		ret = __v4l2_ctrl_s_ctrl(ctrl, temperature);
		break;
	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}

static const struct v4l2_ctrl_ops vgxy61_ctrl_ops = {
	.g_volatile_ctrl = vgxy61_g_volatile_ctrl,
	.s_ctrl = vgxy61_s_ctrl,
};

static const struct v4l2_ctrl_config vgxy61_pwl_ctrl = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_PWL,
	.name		= "Compression enable",
	.type		= V4L2_CTRL_TYPE_BOOLEAN,
	.min		= 0,
	.max		= 1,
	.step		= 1,
	.def		= 1,
	.flags		= 0,
};

static const struct v4l2_ctrl_config vgxy61_hdr_ctrl = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_HDR,
	.name		= "Hdr modes",
	.type		= V4L2_CTRL_TYPE_MENU,
	.min		= 0,
	.max		= ARRAY_SIZE(vgxy61_hdr_modes) - 1,
	.def		= 1,
	.qmenu		= vgxy61_hdr_modes,
};

static const struct v4l2_ctrl_config vgxy61_gpio0_ctrl = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIO0_MODE,
	.name		= "Gpio0 mode",
	.type		= V4L2_CTRL_TYPE_MENU,
	.max		= ARRAY_SIZE(vgxy61_gpios_modes) - 1,
	.qmenu		= vgxy61_gpios_modes,
};

static const struct v4l2_ctrl_config vgxy61_gpio1_ctrl = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIO1_MODE,
	.name		= "Gpio1 mode",
	.type		= V4L2_CTRL_TYPE_MENU,
	.max		= ARRAY_SIZE(vgxy61_gpios_modes) - 1,
	.qmenu		= vgxy61_gpios_modes,
};

static const struct v4l2_ctrl_config vgxy61_gpio2_ctrl = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIO2_MODE,
	.name		= "Gpio2 mode",
	.type		= V4L2_CTRL_TYPE_MENU,
	.max		= ARRAY_SIZE(vgxy61_gpios_modes) - 1,
	.qmenu		= vgxy61_gpios_modes,
};

static const struct v4l2_ctrl_config vgxy61_gpio3_ctrl = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIO3_MODE,
	.name		= "Gpio3 mode",
	.type		= V4L2_CTRL_TYPE_MENU,
	.max		= ARRAY_SIZE(vgxy61_gpios_modes) - 1,
	.qmenu		= vgxy61_gpios_modes,
};

static const struct v4l2_ctrl_config vgxy61_strobe_pol = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIOS_POLARITY,
	.name		= "Gpios polarity",
	.type		= V4L2_CTRL_TYPE_INTEGER,
	.min		= 0,
	.max		= 1,
	.step		= 1,
	.def		= 0,
	.flags		= 0,
};

static const struct v4l2_ctrl_config vgxy61_strobe_long_start_delay = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIOS_STROBE_LONG_START_DELAY,
	.name		= "Delay in line for start of long strobe",
	.type		= V4L2_CTRL_TYPE_INTEGER,
	.min		= -128,
	.max		= 127,
	.step		= 1,
	.def		= 0,
	.flags		= 0,
};

static const struct v4l2_ctrl_config vgxy61_strobe_long_end_delay = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIOS_STROBE_LONG_END_DELAY,
	.name		= "Delay in line for end of long strobe",
	.type		= V4L2_CTRL_TYPE_INTEGER,
	.min		= -128,
	.max		= 127,
	.step		= 1,
	.def		= 0,
	.flags		= 0,
};

static const struct v4l2_ctrl_config vgxy61_strobe_short_start_delay = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIOS_STROBE_SHORT_START_DELAY,
	.name		= "Delay in line for start of short strobe",
	.type		= V4L2_CTRL_TYPE_INTEGER,
	.min		= -128,
	.max		= 127,
	.step		= 1,
	.def		= 0,
	.flags		= 0,
};

static const struct v4l2_ctrl_config vgxy61_strobe_short_end_delay = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_GPIOS_STROBE_SHORT_END_DELAY,
	.name		= "Delay in line for end of short strobe",
	.type		= V4L2_CTRL_TYPE_INTEGER,
	.min		= -128,
	.max		= 127,
	.step		= 1,
	.def		= 0,
	.flags		= 0,
};

static const struct v4l2_ctrl_config vgxy61_slave_ctrl = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_SLAVE,
	.name		= "Slave mode",
	.type		= V4L2_CTRL_TYPE_BOOLEAN,
	.min		= 0,
	.max		= 1,
	.step		= 1,
	.def		= 0,
	.flags		= 0,
};

static const struct v4l2_ctrl_config vgxy61_temp_ctrl = {
	.ops		= &vgxy61_ctrl_ops,
	.id		= V4L2_CID_TEMPERATURE,
	.name		= "Temperature in °C",
	.type		= V4L2_CTRL_TYPE_INTEGER,
	.min		= -128,
	.max		= 128,
	.step		= 1,
};

static int vgxy61_init_controls(struct vgxy61_dev *sensor)
{
	const struct v4l2_ctrl_ops *ops = &vgxy61_ctrl_ops;
	struct v4l2_ctrl_handler *hdl = &sensor->ctrl_handler;
	struct v4l2_ctrl *ctrl;
	int ret;

	v4l2_ctrl_handler_init(hdl, 16);
	/* we can use our own mutex for the ctrl lock */
	hdl->lock = &sensor->lock;
	/* V4L2_CID_EXPOSURE */
	v4l2_ctrl_new_std(hdl, ops, V4L2_CID_EXPOSURE, 1, 500, 1, 10);
	/* V4L2_CID_GAIN. This is 8.8 fixed point value */
	v4l2_ctrl_new_std(hdl, ops, V4L2_CID_GAIN, 0, 0x3fff, 1, 0x100);
	/* add flipping */
	v4l2_ctrl_new_std(hdl, ops, V4L2_CID_VFLIP, 0, 1, 1, 0);
	v4l2_ctrl_new_std(hdl, ops, V4L2_CID_HFLIP, 0, 1, 1, 0);
	/* add V4L2_CID_PWL */
	v4l2_ctrl_new_custom(hdl, &vgxy61_pwl_ctrl, NULL);
	/* add pattern generator */
	v4l2_ctrl_new_std_menu_items(hdl, ops, V4L2_CID_TEST_PATTERN,
				     ARRAY_SIZE(vgxy61_test_pattern_menu) - 1,
				     0, 0, vgxy61_test_pattern_menu);
	/* add V4L2_CID_HDR */
	v4l2_ctrl_new_custom(hdl, &vgxy61_hdr_ctrl, NULL);
	/* add V4L2_CID_PIXEL_RATE */
	ctrl = v4l2_ctrl_new_std(hdl, ops, V4L2_CID_PIXEL_RATE, 1, INT_MAX, 1,
				 get_pixel_rate(sensor));
	ctrl->flags |= V4L2_CTRL_FLAG_VOLATILE | V4L2_CTRL_FLAG_READ_ONLY;
	ctrl = v4l2_ctrl_new_int_menu(hdl, ops, V4L2_CID_LINK_FREQ,
				      ARRAY_SIZE(link_freq) - 1, 0, link_freq);
	ctrl->flags |= V4L2_CTRL_FLAG_READ_ONLY;
	/* gpios stuff */
	v4l2_ctrl_new_custom(hdl, &vgxy61_gpio0_ctrl, NULL);
	v4l2_ctrl_new_custom(hdl, &vgxy61_gpio1_ctrl, NULL);
	v4l2_ctrl_new_custom(hdl, &vgxy61_gpio2_ctrl, NULL);
	v4l2_ctrl_new_custom(hdl, &vgxy61_gpio3_ctrl, NULL);
	v4l2_ctrl_new_custom(hdl, &vgxy61_strobe_pol, NULL);
	v4l2_ctrl_new_custom(hdl, &vgxy61_strobe_long_start_delay, NULL);
	v4l2_ctrl_new_custom(hdl, &vgxy61_strobe_long_end_delay, NULL);
	v4l2_ctrl_new_custom(hdl, &vgxy61_strobe_short_start_delay, NULL);
	v4l2_ctrl_new_custom(hdl, &vgxy61_strobe_short_end_delay, NULL);
	/* add V4L2_CID_SLAVE */
	v4l2_ctrl_new_custom(hdl, &vgxy61_slave_ctrl, NULL);
	/* temperature ctrl */
	ctrl = v4l2_ctrl_new_custom(hdl, &vgxy61_temp_ctrl, NULL);
	ctrl->flags |= V4L2_CTRL_FLAG_VOLATILE | V4L2_CTRL_FLAG_READ_ONLY;

	if (hdl->error) {
		ret = hdl->error;
		goto free_ctrls;
	}

	sensor->sd.ctrl_handler = hdl;
	return 0;

free_ctrls:
	v4l2_ctrl_handler_free(hdl);
	return ret;
}

static const struct v4l2_subdev_core_ops vgxy61_core_ops = {
};

static const struct v4l2_subdev_video_ops vgxy61_video_ops = {
	.s_stream = vgxy61_s_stream,
	.g_frame_interval = vgxy61_g_frame_interval,
	.s_frame_interval = vgxy61_s_frame_interval,
};

static const struct v4l2_subdev_pad_ops vgxy61_pad_ops = {
	.enum_mbus_code = vgxy61_enum_mbus_code,
	.get_fmt = vgxy61_get_fmt,
	.set_fmt = vgxy61_set_fmt,
	.enum_frame_size = vgxy61_enum_frame_size,
	.enum_frame_interval = vgxy61_enum_frame_interval,
};

static const struct v4l2_subdev_ops vgxy61_subdev_ops = {
	.core = &vgxy61_core_ops,
	.video = &vgxy61_video_ops,
	.pad = &vgxy61_pad_ops,
};

static const struct media_entity_operations vgxy61_subdev_entity_ops = {
	.link_validate = v4l2_subdev_link_validate,
};

#if LINUX_VERSION_CODE < KERNEL_VERSION(4,20,0)
static int vgxy61_tx_from_ep(struct vgxy61_dev *sensor,
			     struct fwnode_handle *endpoint)
{
	struct i2c_client *client = sensor->i2c_client;
	u32 log2phy[5] = {~0, ~0, ~0, ~0, ~0};
	u32 phy2log[5] = {~0, ~0, ~0, ~0, ~0};
	int polarities[5] = {0, 0, 0, 0, 0};
	struct v4l2_fwnode_endpoint *ep;
	int l_nb;
	int p, l;
	int i;

	ep = v4l2_fwnode_endpoint_alloc_parse(endpoint);
	if (IS_ERR(ep))
		goto error_alloc;

	if (ep->bus_type != V4L2_MBUS_CSI2) {
		dev_err(&client->dev, "invalid bus type, must be CSI2\n");
		goto error_ep;
	}

	l_nb = ep->bus.mipi_csi2.num_data_lanes;
	if (l_nb != 1 && l_nb != 2 && l_nb != 4) {
		dev_err(&client->dev, "invalid data lane number %d\n", l_nb);
		goto error_ep;
	}

	/* build  log2phy, phy2log and polarities from ep info */
	log2phy[0] = ep->bus.mipi_csi2.clock_lane;
	phy2log[log2phy[0]] = 0;
	for (l = 1; l < l_nb + 1; l++) {
		log2phy[l] = ep->bus.mipi_csi2.data_lanes[l - 1];
		phy2log[log2phy[l]] = l;
	}
	/*
	 * then fill remaining slots for every physical slot have something
	 * valid for hardware stuff.
	 */
	for (p = 0; p < 5; p++) {
		if (phy2log[p] != ~0)
			continue;
		phy2log[p] = l;
		log2phy[l] = p;
		l++;
	}
	for (l = 0; l < l_nb + 1; l++)
		polarities[l] = ep->bus.mipi_csi2.lane_polarities[l];

	if (log2phy[0] != 0) {
		dev_err(&client->dev, "clk lane must be map to physical lane 0\n");
		goto error_ep;
	}
	sensor->oif_ctrl = (polarities[4] << 15) + ((phy2log[4] - 1) << 13) +
			   (polarities[3] << 12) + ((phy2log[3] - 1) << 10) +
			   (polarities[2] <<  9) + ((phy2log[2] - 1) <<  7) +
			   (polarities[1] <<  6) + ((phy2log[1] - 1) <<  4) +
			   (polarities[0] <<  3) +
			   l_nb;
	sensor->nb_of_lane = l_nb;

	dev_dbg(&client->dev, "tx use %d lanes", l_nb);
	for (i = 0; i < 5; i++) {
		dev_dbg(&client->dev, "log2phy[%d] = %d", i, log2phy[i]);
		dev_dbg(&client->dev, "phy2log[%d] = %d", i, phy2log[i]);
		dev_dbg(&client->dev, "polarity[%d] = %d", i, polarities[i]);
	}
	dev_dbg(&client->dev, "oif_ctrl = 0x%04x\n", sensor->oif_ctrl);

	v4l2_fwnode_endpoint_free(ep);

	return 0;

error_ep:
	v4l2_fwnode_endpoint_free(ep);
error_alloc:

	return -EINVAL;
}
#else
static int vgxy61_tx_from_ep(struct vgxy61_dev *sensor,
			     struct fwnode_handle *endpoint)
{
	struct v4l2_fwnode_endpoint ep = { .bus_type = V4L2_MBUS_CSI2_DPHY };
	struct i2c_client *client = sensor->i2c_client;
	u32 log2phy[5] = {~0, ~0, ~0, ~0, ~0};
	u32 phy2log[5] = {~0, ~0, ~0, ~0, ~0};
	int polarities[5] = {0, 0, 0, 0, 0};
	int l_nb;
	int p, l;
	int ret;
	int i;

	ret = v4l2_fwnode_endpoint_alloc_parse(endpoint, &ep);
	if (ret)
		goto error_alloc;

	l_nb = ep.bus.mipi_csi2.num_data_lanes;
	if (l_nb != 1 && l_nb != 2 && l_nb != 4) {
		dev_err(&client->dev, "invalid data lane number %d\n", l_nb);
		goto error_ep;
	}

	/* build  log2phy, phy2log and polarities from ep info */
	log2phy[0] = ep.bus.mipi_csi2.clock_lane;
	phy2log[log2phy[0]] = 0;
	for (l = 1; l < l_nb + 1; l++) {
		log2phy[l] = ep.bus.mipi_csi2.data_lanes[l - 1];
		phy2log[log2phy[l]] = l;
	}
	/*
	 * then fill remaining slots for every physical slot have something
	 * valid for hardware stuff.
	 */
	for (p = 0; p < 5; p++) {
		if (phy2log[p] != ~0)
			continue;
		phy2log[p] = l;
		log2phy[l] = p;
		l++;
	}
	for (l = 0; l < l_nb + 1; l++)
		polarities[l] = ep.bus.mipi_csi2.lane_polarities[l];

	if (log2phy[0] != 0) {
		dev_err(&client->dev, "clk lane must be map to physical lane 0\n");
		goto error_ep;
	}
	sensor->oif_ctrl = (polarities[4] << 15) + ((phy2log[4] - 1) << 13) +
			   (polarities[3] << 12) + ((phy2log[3] - 1) << 10) +
			   (polarities[2] <<  9) + ((phy2log[2] - 1) <<  7) +
			   (polarities[1] <<  6) + ((phy2log[1] - 1) <<  4) +
			   (polarities[0] <<  3) +
			   l_nb;
	sensor->nb_of_lane = l_nb;

	dev_dbg(&client->dev, "tx use %d lanes", l_nb);
	for (i = 0; i < 5; i++) {
		dev_dbg(&client->dev, "log2phy[%d] = %d", i, log2phy[i]);
		dev_dbg(&client->dev, "phy2log[%d] = %d", i, phy2log[i]);
		dev_dbg(&client->dev, "polarity[%d] = %d", i, polarities[i]);
	}
	dev_dbg(&client->dev, "oif_ctrl = 0x%04x\n", sensor->oif_ctrl);

	v4l2_fwnode_endpoint_free(&ep);

	return 0;

error_ep:
	v4l2_fwnode_endpoint_free(&ep);
error_alloc:

	return -EINVAL;
}
#endif

static int vgxy61_configure(struct vgxy61_dev *sensor)
{
	struct i2c_client *client = sensor->i2c_client;
	unsigned int prediv;
	unsigned int mult;
	int ret;

	compute_pll_parameters_by_freq(sensor->clk_freq, &prediv, &mult);
	/* cache line_length value */
	ret = vgxy61_read_reg16(sensor, DEVICE_LINE_LENGTH,
				&sensor->line_length);
	if (ret)
		return ret;
	/* configure clocks */
	ret = vgxy61_write_reg32(sensor, DEVICE_EXT_CLOCK, sensor->clk_freq);
	if (ret)
		return ret;
	ret = vgxy61_write_reg(sensor, DEVICE_CLK_PLL_PREDIV, prediv);
	if (ret)
		return ret;
	ret = vgxy61_write_reg(sensor, DEVICE_CLK_SYS_PLL_MULT, mult);
	if (ret)
		return ret;
	/* configure interface */
	ret = vgxy61_write_reg16(sensor, DEVICE_OIF_CTRL, sensor->oif_ctrl);
	if (ret)
		return ret;
	/* enable pwm compression */
	ret = vgxy61_write_reg(sensor, DEVICE_FRAME_CONTENT_CTRL, 1);
	if (ret)
		return ret;
	/* and hdr linearize mode */
	ret = vgxy61_write_reg(sensor, DEVICE_HDR_CTRL, 1);
	if (ret)
		return ret;
	/* disable asil lines */
	ret = vgxy61_write_reg(sensor, DEVICE_BYPASS_CTRL, 4);
	if (ret)
		return ret;
	/* gpios default to disabled mode */
	ret = vgxy61_write_reg16(sensor, DEVICE_SIGNALS_CTRL, 0);
	if (ret)
		return ret;
	/* set pattern generator solid to middle value */
	ret = vgxy61_write_reg16(sensor, DEVICE_PATGEN_LONG_DATA_GR, 0x800);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_PATGEN_LONG_DATA_R, 0x800);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_PATGEN_LONG_DATA_B, 0x800);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_PATGEN_LONG_DATA_GB, 0x800);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_PATGEN_SHORT_DATA_GR, 0x800);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_PATGEN_SHORT_DATA_R, 0x800);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_PATGEN_SHORT_DATA_B, 0x800);
	if (ret)
		return ret;
	ret = vgxy61_write_reg16(sensor, DEVICE_PATGEN_SHORT_DATA_GB, 0x800);
	if (ret)
		return ret;

	sensor->data_rate_in_mbps = (mult * sensor->clk_freq) / prediv;
	sensor->pclk = (sensor->data_rate_in_mbps * 2) / 10;
	dev_dbg(&client->dev, "clock prediv = %d", prediv);
	dev_dbg(&client->dev, "clock mult = %d", mult);
	dev_info(&client->dev, "data rate = %d mbps",
		 sensor->data_rate_in_mbps);

	return 0;
}

static int vgxy61_patch(struct vgxy61_dev *sensor)
{
	struct i2c_client *client = sensor->i2c_client;
	u16 patch;
	int ret;

	ret = vgxy61_write_array(sensor, 0x2000, sizeof(array_0x2000),
				 array_0x2000);
	if (ret)
		return ret;

	ret = vgxy61_write_reg(sensor, DEVICE_STBY, 0x10);
	if (ret)
		return ret;

	ret = vgxy61_poll_reg(sensor, DEVICE_STBY, 0);
	if (ret)
		return ret;

	ret = vgxy61_read_reg16(sensor, DEVICE_FWPATCH_REVISION, &patch);
	if (ret)
		return ret;

	if (patch != (DEVICE_FWPATCH_REVISION_MAJOR << 12) +
		     (DEVICE_FWPATCH_REVISION_MINOR << 8) +
		     DEVICE_FWPATCH_REVISION_MICRO) {
		dev_err(&client->dev, "bad patch version expected %d.%d.%d got %d.%d.%d",
			DEVICE_FWPATCH_REVISION_MAJOR,
			DEVICE_FWPATCH_REVISION_MINOR,
			DEVICE_FWPATCH_REVISION_MICRO,
			patch >> 12, (patch >> 8) & 0x0f, patch & 0xff);
		return -ENODEV;
	}
	dev_info(&client->dev, "patch %d.%d.%d applied",
		patch >> 12, (patch >> 8) & 0x0f, patch & 0xff);

	return 0;
}

static int vgxy61_detect_cut_version(struct vgxy61_dev *sensor)
{
	struct i2c_client *client = sensor->i2c_client;
	u16 device_rev;
	int ret;

	ret = vgxy61_read_reg16(sensor, DEVICE_REVISION, &device_rev);
	if (ret)
		return ret;

	switch (device_rev >> 8) {
	case 0xA:
		dev_info(&client->dev, "Cut1 detected");
		dev_err(&client->dev, "Cut1 not supported by this driver");
		return -ENODEV;
	case 0xB:
		dev_info(&client->dev, "Cut2 detected");
		return 0;
	case 0xC:
		dev_info(&client->dev, "Cut3 detected");
		return 0;
	default:
		dev_err(&client->dev, "Unable to detect cut version");
		return -ENODEV;;
	}
}

static int vgxy61_detect(struct vgxy61_dev *sensor)
{
	struct i2c_client *client = sensor->i2c_client;
	u16 id = 0;
	int ret;
	u8 st;

	ret = vgxy61_read_reg16(sensor, DEVICE_MODEL_ID_REG, &id);
	if (ret)
		return ret;
	if (id != VG5661_MODEL_ID && id != VG5761_MODEL_ID) {
		dev_warn(&client->dev, "Unsupported sensor id %x", id);
		return -ENODEV;
	}
	dev_dbg(&client->dev, "detected sensor id = 0x%04x", id);

	if (id == VG5761_MODEL_ID) {
		sensor->sensor_width = VGX761_WIDTH;
		sensor->sensor_height = VGX761_HEIGHT;
		sensor->sensor_modes = vgx761_mode_data;
		sensor->current_mode = &vgx761_mode_data[VGX761_DEFAULT_MODE];
		sensor->is_expo_valid = is_expo_valid_vgx761;
		sensor->sensor_rates = vgx761_sensor_frame_rates;
	} else if (id == VG5661_MODEL_ID) {
		sensor->sensor_width = VGX661_WIDTH;
		sensor->sensor_height = VGX661_HEIGHT;
		sensor->sensor_modes = vgx661_mode_data;
		sensor->current_mode = &vgx661_mode_data[VGX661_DEFAULT_MODE];
		sensor->is_expo_valid = is_expo_valid_vgx661;
		sensor->sensor_rates = vgx661_sensor_frame_rates;
	}

	ret = vgxy61_wait_state(sensor, SENSOR_SW_STBY);
	if (ret)
		return ret;

	ret = vgxy61_read_reg(sensor, DEVICE_NVM, &st);
	if (ret)
		return ret;
	if (st != SENSOR_NVM_OK)
		dev_warn(&client->dev, "Bad nvm state got %d", st);

	/* detect cut version */
	ret = vgxy61_detect_cut_version(sensor);
	if (ret)
		return ret;

	return 0;
}

static int vgxy61_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct fwnode_handle *endpoint;
	struct vgxy61_dev *sensor;
	int ret;

	sensor = devm_kzalloc(dev, sizeof(*sensor), GFP_KERNEL);
	if (!sensor)
		return -ENOMEM;

	sensor->i2c_client = client;
	sensor->streaming = false;
	sensor->fmt.code = MEDIA_BUS_FMT_SGBRG8_1X8;
	sensor->fmt.field = V4L2_FIELD_NONE;
	sensor->fmt.colorspace = V4L2_COLORSPACE_SRGB;
	sensor->frame_interval.numerator = 1;
	sensor->frame_interval.denominator = 60;
	sensor->expo_ms = 10;

	endpoint = fwnode_graph_get_next_endpoint(
		of_fwnode_handle(dev->of_node), NULL);
	if (!endpoint) {
		dev_err(dev, "endpoint node not found\n");
		return -EINVAL;
	}

	ret = vgxy61_tx_from_ep(sensor, endpoint);
	fwnode_handle_put(endpoint);
	if (ret) {
		dev_err(dev, "Failed to parse endpoint %d\n", ret);
		return ret;
	}

	sensor->xclk = devm_clk_get(dev, "xclk");
	if (IS_ERR(sensor->xclk)) {
		dev_err(dev, "failed to get xclk\n");
		return PTR_ERR(sensor->xclk);
	}
	sensor->clk_freq = clk_get_rate(sensor->xclk);
	if (sensor->clk_freq < 6000000 || sensor->clk_freq > 27000000) {
		dev_err(dev, "Only 6Mhz-27Mhz clock range supported. provide %d Hz\n",
			sensor->clk_freq);
		return -EINVAL;
	}

	v4l2_i2c_subdev_init(&sensor->sd, client, &vgxy61_subdev_ops);
	sensor->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	sensor->pad.flags = MEDIA_PAD_FL_SOURCE;
	sensor->sd.entity.ops = &vgxy61_subdev_entity_ops;
	sensor->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;

	ret = media_entity_pads_init(&sensor->sd.entity, 1, &sensor->pad);
	if (ret) {
		dev_err(&client->dev, "pads init failed %d", ret);
		return ret;
	}

	/* request optional reset pin */
	sensor->reset_gpio = devm_gpiod_get_optional(dev, "reset",
						     GPIOD_OUT_HIGH);

	ret = vgxy61_get_regulators(sensor);
	if (ret) {
		dev_err(&client->dev, "failed to get regulators %d", ret);
		goto entity_cleanup;
	}

	ret = regulator_bulk_enable(VGXY61_NUM_SUPPLIES, sensor->supplies);
	if (ret) {
		dev_err(&client->dev, "failed to enable regulators %d", ret);
		goto entity_cleanup;
	}

	ret = clk_prepare_enable(sensor->xclk);
	if (ret) {
		dev_err(&client->dev, "failed to enable clock %d", ret);
		goto disable_bulk;
	}

	mutex_init(&sensor->lock);

	/* apply reset sequence */
	if (sensor->reset_gpio)
		vgxy61_apply_reset(sensor);

	ret = vgxy61_detect(sensor);
	if (ret) {
		dev_err(&client->dev, "sensor detect failed %d", ret);
		goto disable_clock;
	}
	sensor->fmt.width = sensor->current_mode->width;
	sensor->fmt.height = sensor->current_mode->height;

	ret = vgxy61_patch(sensor);
	if (ret) {
		dev_err(&client->dev, "sensor patch failed %d", ret);
		goto disable_clock;
	}

	ret = vgxy61_configure(sensor);
	if (ret) {
		dev_err(&client->dev, "sensor configuration failed %d", ret);
		goto disable_clock;
	}

	ret = vgxy61_init_controls(sensor);
	if (ret) {
		dev_err(&client->dev, "controls initialization failed %d", ret);
		goto disable_clock;
	}

	ret = v4l2_async_register_subdev(&sensor->sd);
	if (ret) {
		dev_err(&client->dev, "async subdev register failed %d", ret);
		goto disable_clock;
	}

	dev_info(&client->dev, "vgxy61 probe successfully");

	return 0;

disable_clock:
	clk_disable_unprepare(sensor->xclk);
disable_bulk:
	regulator_bulk_disable(VGXY61_NUM_SUPPLIES, sensor->supplies);
entity_cleanup:
	mutex_destroy(&sensor->lock);
	media_entity_cleanup(&sensor->sd.entity);
	return ret;
}

static int vgxy61_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct vgxy61_dev *sensor = to_vgxy61_dev(sd);

	v4l2_async_unregister_subdev(&sensor->sd);
	clk_disable_unprepare(sensor->xclk);
	mutex_destroy(&sensor->lock);
	media_entity_cleanup(&sensor->sd.entity);
	regulator_bulk_disable(VGXY61_NUM_SUPPLIES, sensor->supplies);

	return 0;
}

static const struct of_device_id vgxy61_dt_ids[] = {
	{ .compatible = "st,st-vgxy61" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, vgxy61_dt_ids);

static struct i2c_driver vgxy61_i2c_driver = {
	.driver = {
		.name  = "st-vgxy61",
		.of_match_table = vgxy61_dt_ids,
	},
	.probe_new = vgxy61_probe,
	.remove = vgxy61_remove,
};

module_i2c_driver(vgxy61_i2c_driver);

MODULE_AUTHOR("Mickael Guene <mickael.guene@st.com>");
MODULE_DESCRIPTION("vgxy61 Camera Subdev Driver");
MODULE_LICENSE("GPL v2");
