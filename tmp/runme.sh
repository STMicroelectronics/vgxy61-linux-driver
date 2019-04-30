#!/bin/bash -ex

# define proxy
export http_proxy=http://docker-squid.st.com:3128
export https_proxy=http://docker-squid.st.com:3128

# define environment variable need by ./runme.sh
export LINUX_HEADERS=linux-headers-4.19.34-st

# build it
echo /local/home/guenem/work/v4l2/drivers/vx5y61
cp -Rf source.ori source
cd source
./runme.sh

mv out/*.deb /root/export/.
chown  2530:44988 /root/export/*.deb

