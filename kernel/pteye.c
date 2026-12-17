// SPDX-License-Identifier: GPL-2.0-only

#include <linux/module.h>
#include <linux/init.h>
#include <linux/printk.h>

static int __init pteye_init(void) {
    printk(KERN_INFO "PTEye: the eye awakens\n");
    return 0;
}

static void __exit pteye_exit(void) {
    printk(KERN_INFO "PTEye: the eye closes\n");
}

module_init(pteye_init);
module_exit(pteye_exit);
MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Dianich <podsivalenkodiana@gmail.com>");
MODULE_DESCRIPTION("PTEye - The all-seeing eye of process page tables");
MODULE_VERSION("0.1.0");
