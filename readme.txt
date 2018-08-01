* d410c

modprobe  videodev
modprobe  media
modprobe  v4l2-common
modprobe  v4l2-fwnode

rmmod qcom_camss && rmmod vx5y61
insmod  vx5y61.ko debug=3 && modprobe qcom_camss

media-ctl -d /dev/media0 -l '"msm_csiphy1":1->"msm_csid1":0[1],"msm_csid1":1->"msm_ispif1":0[1],"msm_ispif1":1->"msm_vfe0_rdi1":0[1]'

* qvga
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/320x240@1/60 field:none],"msm_csiphy1":0[fmt:SGBRG8/320x240 field:none],"msm_csid1":0[fmt:SGBRG8/320x240 field:none],"msm_ispif1":0[fmt:SGBRG8/320x240 field:none],"msm_vfe0_rdi1":0[fmt:SGBRG8/320x240 field:none]'

gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=320,height=240' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
./yavta/yavta /dev/video0 --file='/run/frame-#.bin' -f SGBRG8 -s 320x240 --capture=3

* vga
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/640x480@1/60 field:none],"msm_csiphy1":0[fmt:SGBRG8/640x480 field:none],"msm_csid1":0[fmt:SGBRG8/640x480 field:none],"msm_ispif1":0[fmt:SGBRG8/640x480 field:none],"msm_vfe0_rdi1":0[fmt:SGBRG8/640x480 field:none]'
gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=640,height=480' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
./yavta/yavta /dev/video0 --file='/run/frame-#.bin' -f SGBRG8 -s 640x480 --capture=3

* 720p
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/1280x720@1/5 field:none],"msm_csiphy1":0[fmt:SGBRG8/1280x720 field:none],"msm_csid1":0[fmt:SGBRG8/1280x720 field:none],"msm_ispif1":0[fmt:SGBRG8/1280x720 field:none],"msm_vfe0_rdi1":0[fmt:SGBRG8/1280x720 field:none]'
gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=1280,height=720' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
./yavta/yavta /dev/video0 --file='/run/frame-#.bin' -f SGBRG8 -s 1280x720 --capture=3

* fullhd
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/1920x1080@1/5 field:none],"msm_csiphy1":0[fmt:SGBRG8/1920x1080 field:none],"msm_csid1":0[fmt:SGBRG8/1920x1080 field:none],"msm_ispif1":0[fmt:SGBRG8/1920x1080 field:none],"msm_vfe0_rdi1":0[fmt:SGBRG8/1920x1080 field:none]'
gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=1920,height=1080' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
./yavta/yavta /dev/video0 --file='/run/frame-#.bin' -f SGBRG8 -s 1920x1080 --capture=3

* streaming on host first
gst-launch-1.0 udpsrc port=1234 ! application/x-rtp,encoding-name=H264,payload=96 ! rtph264depay ! h264parse ! avdec_h264 ! videoconvert ! fpsdisplaysink video-sink=autovideosink
* on target then
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/640x480@1/15 field:none],"msm_csiphy1":0[fmt:SGBRG8/640x480 field:none],"msm_csid1":0[fmt:SGBRG8/640x480 field:none],"msm_ispif1":0[fmt:SGBRG8/640x480 field:none],"msm_vfe0_rdi1":0[fmt:SGBRG8/640x480 field:none]'
gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=640,height=480' ! bayer2rgb ! videoconvert ! v4l2h264enc extra-controls="controls,h264_entropy_mode=1,video_bitrate=5000000;" ! h264parse config-interval=1 ! rtph264pay ! udpsink host=10.129.172.100 port=1234

** mjpeg je monte a 50 hz en vga
media-ctl -d /dev/media0 -V '"vx5y61 4-0010":0[fmt:SGBRG8/640x480@1/60 field:none],"msm_csiphy1":0[fmt:SGBRG8/640x480 field:none],"msm_csid1":0[fmt:SGBRG8/640x480 field:none],"msm_ispif1":0[fmt:SGBRG8/640x480 field:none],"msm_vfe0_rdi1":0[fmt:SGBRG8/640x480 field:none]'
gst-launch-1.0 udpsrc port=5000 ! application/x-rtp,encoding-name=JPEG,payload=26 ! rtpjpegdepay ! jpegdec ! videoconvert ! fpsdisplaysink video-sink=autovideosink
gst-launch-1.0   v4l2src device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=640,height=480' ! bayer2rgb ! videoconvert ! 'video/x-raw,format=I420' ! queue ! jpegenc ! rtpjpegpay ! udpsink host=10.129.172.100 port=5000

* rpi3

sudo insmod  vx5y61.ko debug=3


sudo rmmod bcm2835_unicam && sudo rmmod vx5y61
sudo insmod  vx5y61.ko debug=3 && sudo insmod bcm2835-unicam.ko

./yavta_master/yavta /dev/video0 --file -f SGBRG8 -s 640x480 --capture=3
gst-launch-1.0   v4l2src io-mode=1  device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=320,height=240' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
gst-launch-1.0   v4l2src io-mode=1  device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=640,height=480' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink
gst-launch-1.0   v4l2src io-mode=1  device=/dev/video0  ! 'video/x-bayer,format=gbrg,width=1280,height=720' ! bayer2rgb ! videoconvert ! fpsdisplaysink video-sink=fbdevsink

./yavta_master/yavta_git/yavta/yavta /dev/video0  -f SGBRG8 -s 320x240 --capture -D -n 2
./yavta_master/yavta_git/yavta/yavta /dev/video0  -f SGBRG8 -s 640x480 --capture -D -n 2
./yavta_master/yavta_git/yavta/yavta /dev/video0  -f SGBRG8 -s 1280x720 --capture -D -n 2
./yavta_master/yavta_git/yavta/yavta /dev/video0  -f SGBRG8 -s 1920x1080 --capture -D -n 2
