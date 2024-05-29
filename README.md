# ST-VGXY61 Linux driver

## Installation

### Driver

Compile the driver using the Makefile

```
make
```

Place it in the kernel modules folder.

```
sudo cp st-vgxy61.ko /lib/modules/$(uname -r)
```

Resolve modules dependencies.

```
sudo depmod -a
```

### Device tree

Compile the device tree overlay matching your platform and plugin board from the `dts` folder.

```
sudo dtc <device-tree>.dts -o /boot/firmware/overlays/<device-tree>.dtbo
```

Set the device tree overlay in your platform. This may differ from platform to platform. Please refer to your platform documentation.

This is how to set the device tree overlay for Raspberry Pi.

```
echo "dtoverlay=<device-tree>" | sudo tee -a /boot/firmware/config.txt
```

Finally, run `sudo reboot` to test your changes.


## Usage

Run any video capture application to stream from the sensor.
QV4L2 testbench is a well featured test application.

```
sudo apt install qv4l2
qv4l2
```


## Features

Framesizes :

```
$ v4l2-ctl --list-framesizes=GREY
ioctl: VIDIOC_ENUM_FRAMESIZES
	Size: Discrete 1944x1204
	Size: Discrete 1920x1080
	Size: Discrete 1280x720
	Size: Discrete 640x480
	Size: Discrete 320x240
```

Controls :

```
$ v4l2-ctl -L

User Controls

                       exposure 0x00980911 (int)    : min=10 max=1222 step=1 default=200 value=200
                horizontal_flip 0x00980914 (bool)   : default=0 value=0
                  vertical_flip 0x00980915 (bool)   : default=0 value=0
                hdr_sensor_mode 0x00981904 (menu)   : min=0 max=2 default=2 value=2 (No HDR)
				0: HDR linearize
				1: HDR subtraction
				2: No HDR
               temperature_in_c 0x00981920 (int)    : min=-128 max=128 step=1 default=0 value=24 flags=read-only, volatile

Image Source Controls

              vertical_blanking 0x009e0901 (int)    : min=208 max=64455 step=1 default=208 value=208
            horizontal_blanking 0x009e0902 (int)    : min=0 max=2040 step=1 default=120 value=120 flags=read-only
                  analogue_gain 0x009e0903 (int)    : min=0 max=28 step=1 default=0 value=0

Image Processing Controls

                 link_frequency 0x009f0901 (intmenu): min=0 max=0 default=0 value=0 (402000000 0x17f60880) flags=read-only
				0: 402000000 (0x17f60880)
                     pixel_rate 0x009f0902 (int64)  : min=1 max=2147483647 step=1 default=201000000 value=201000000 flags=read-only
                   test_pattern 0x009f0903 (menu)   : min=0 max=7 default=0 value=0 (Disabled)
				0: Disabled
				1: Solid
				2: Colorbar
				3: Gradbar
				4: Hgrey
				5: Vgrey
				6: Dgrey
				7: PN28
                   digital_gain 0x009f0905 (int)    : min=0 max=4095 step=1 default=256 value=256
