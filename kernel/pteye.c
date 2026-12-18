// SPDX-License-Identifier: GPL-2.0-only

#include <linux/module.h>
#include <linux/init.h>
#include <linux/printk.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/string.h>

static int pteye_open(struct inode *node, struct file *f) {
    printk(KERN_INFO "PTEye: the gates are open\n");
    return 0;
}

static int pteye_release(struct inode *node, struct file *f) {
    printk(KERN_INFO "PTEye: the gates are closed\n");
    return 0;
}

static ssize_t pteye_read(struct file *f, char __user *buf, size_t count, loff_t *ppos) {
    const char* message = "PTEye: The eye is watching you\n";
    return simple_read_from_buffer(buf, count, ppos, message, strlen(message));
}

static const struct file_operations pteye_fops = {
    .owner = THIS_MODULE,
    .read = pteye_read,
    .open = pteye_open,
    .release = pteye_release,
};

static struct miscdevice pteye_device = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "pteye",
    .fops = &pteye_fops,
    .mode = 0600,
};

static int __init pteye_init(void) {
    int err;

    err = misc_register(&pteye_device);
    if (err) {
        printk(KERN_ERR "PTEye: the eye does not awaken: %d\n", err);
        return err;
    }

    printk(KERN_INFO "PTEye: the eye awakens\n");
    printk(KERN_INFO "PTEye: /dev/pteye registered, minor=%d\n", pteye_device.minor);
    return 0;
}

static void __exit pteye_exit(void) {
    misc_deregister(&pteye_device);
    printk(KERN_INFO "PTEye: the eye closes\n");
}

module_init(pteye_init);
module_exit(pteye_exit);
MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Dianich <podsivalenkodiana@gmail.com>");
MODULE_DESCRIPTION("PTEye - The all-seeing eye of process page tables");
MODULE_VERSION("0.2.0");
