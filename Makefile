#obj-m += hello-1.o
# obj-m += hello-2.o
# obj-m += hello-3.o
# obj-m += startstop.o
# startstop-objs := start.o stop.o
# obj-m += chardev.o
# obj-m += devicetree.o
#
obj-m += doled.o
doled-objs += i2c-test.o

KDIR ?= /lib/modules/$(shell uname -r)/build

all:
	bear -- make -C $(KDIR) M=$(PWD) modules

clean:
	make -C $(KDIR) M=$(PWD) clean
