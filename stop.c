/*
 *  stop.c - Illustration of multi filed modules
 */

#include <linux/kernel.h>	/* We're doing kernel work */
#include <linux/module.h>	/* Specifically, a module  */

static void __exit exit_stop_module(void)
{
	printk(KERN_INFO "Short is the life of a kernel module\n");
}

module_exit(exit_stop_module)
