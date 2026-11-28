KDIR ?= $(KERNEL_SRC)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

modules_install:
	$(MAKE) -C $(KDIR) M=$(PWD) INSTALL_MOD_DIR=extra modules_install

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
