#obj-m += hello-1.o
obj-m += hello-2.o
obj-m += hello-3.o
obj-m += startstop.o
startstop-objs := start.o stop.o
obj-m += chardev.o

KDIR ?= /lib/modules/$(shell uname -r)/build

all:
	bear -- make -C $(KDIR) M=$(PWD) modules

clean:
	make -C $(KDIR) M=$(PWD) clean
