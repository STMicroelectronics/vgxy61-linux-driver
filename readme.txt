* d410c

modprobe  videodev
modprobe  media
modprobe  v4l2-common
modprobe  v4l2-fwnode

rmmod qcom_camss && rmmod vx5y61
insmod  vx5y61.ko debug=3 && modprobe qcom_camss

media-ctl -d /dev/media0 -l '"msm_csiphy0":1->"msm_csid0":0[1],"msm_csid0":1->"msm_ispif0":0[1],"msm_ispif0":1->"msm_vfe0_rdi0":0[1]'

* qvga
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/320x240@1/60 field:none],"msm_csiphy0":0[fmt:SGBRG8/320x240 field:none],"msm_csid0":0[fmt:SGBRG8/320x240 field:none],"msm_ispif0":0[fmt:SGBRG8/320x240 field:none],"msm_vfe0_rdi0":0[fmt:SGBRG8/320x240 field:none]'
gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=320,height=240' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
./yavta/yavta /dev/video0 --file='/run/frame-#.bin' -f SGBRG8 -s 320x240 --capture=3

* vga
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/640x480@1/60 field:none],"msm_csiphy0":0[fmt:SGBRG8/640x480 field:none],"msm_csid0":0[fmt:SGBRG8/640x480 field:none],"msm_ispif0":0[fmt:SGBRG8/640x480 field:none],"msm_vfe0_rdi0":0[fmt:SGBRG8/640x480 field:none]'
gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=640,height=480' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
./yavta/yavta /dev/video0 --file='/run/frame-#.bin' -f SGBRG8 -s 640x480 --capture=3

* 720p
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/1280x720@1/5 field:none],"msm_csiphy0":0[fmt:SGBRG8/1280x720 field:none],"msm_csid0":0[fmt:SGBRG8/1280x720 field:none],"msm_ispif0":0[fmt:SGBRG8/1280x720 field:none],"msm_vfe0_rdi0":0[fmt:SGBRG8/1280x720 field:none]'
gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=1280,height=720' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
./yavta/yavta /dev/video0 --file='/run/frame-#.bin' -f SGBRG8 -s 1280x720 --capture=3

* rpi3

sudo insmod  vx5y61.ko debug=3


sudo rmmod bcm2835_unicam && sudo rmmod vx5y61
sudo insmod  vx5y61.ko debug=3 && sudo insmod bcm2835-unicam.ko

SGRBG12
./yavta_master/yavta /dev/video0 --file -f SGBRG8 -s 640x480 --capture=3





echo 0 > /sys/class/gpio/gpio133/value
sleep 1
echo 1 > /sys/class/gpio/gpio133/value

