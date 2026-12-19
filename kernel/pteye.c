// SPDX-License-Identifier: GPL-2.0-only

#include <linux/module.h>
#include <linux/init.h>
#include <linux/printk.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/errno.h>
#include <linux/mutex.h>

#include "../include/pteye_ioctl.h"

struct pteye_context {
    __s32 target_pid;
    struct mutex lock;
};

static int pteye_open(struct inode *node, struct file *f) {
    struct pteye_context* p_context = kzalloc(sizeof(*p_context), GFP_KERNEL);
    if (p_context == NULL) {
        return -ENOMEM;
    }

    mutex_init(&p_context->lock);
    f->private_data = p_context;

    printk(KERN_INFO "PTEye: the gates are open\n");
    return 0;
}

static int pteye_release(struct inode *node, struct file *f) {
    struct pteye_context* p_context = f->private_data;
    kfree(p_context);
    f->private_data = NULL;

    printk(KERN_INFO "PTEye: the gates are closed\n");
    return 0;
}

static ssize_t pteye_read(struct file *f, char __user *buf, size_t count, loff_t *ppos) {
    struct pteye_context* p_context = f->private_data;

    char message[128];
    __s32 pid;
    size_t message_len;

    mutex_lock(&p_context->lock);
    pid = p_context->target_pid;
    mutex_unlock(&p_context->lock);

    if (pid == 0) {
        return -ENODATA;
    }

    message_len = scnprintf(message, sizeof(message), "PTEye: The eye is watching you\nTarget PID: %d\n", pid);

    return simple_read_from_buffer(buf, count, ppos, message, message_len);
}

static long pteye_ioctl(struct file *f, unsigned int cmd, unsigned long arg) {
    struct pteye_context* p_context = f->private_data;
    __s32 pid;

    switch(cmd) {
        case PTEYE_SET_PID: {
            if (copy_from_user(&pid, (const void __user *)arg, sizeof(pid))) {
                return -EFAULT;
            }

            if (pid <= 0) {
                return -EINVAL;
            }

            mutex_lock(&p_context->lock);
            if (p_context->target_pid != 0) {
                mutex_unlock(&p_context->lock);
                return -EBUSY;
            }

            p_context->target_pid = pid;
            mutex_unlock(&p_context->lock);

            return 0;
        }
        default:
            return -ENOTTY;
    }
}

static const struct file_operations pteye_fops = {
    .owner = THIS_MODULE,
    .read = pteye_read,
    .open = pteye_open,
    .release = pteye_release,
    .unlocked_ioctl = pteye_ioctl,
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
MODULE_VERSION("0.3.0");
