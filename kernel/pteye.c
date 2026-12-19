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
#include <linux/pid.h>
#include <linux/sched.h>
#include <linux/sched/task.h>
#include <linux/sched/mm.h>
#include <linux/mm.h>
#include <linux/capability.h>
#include <linux/pagewalk.h>
#include <linux/vmalloc.h>
#include <asm/pgtable.h>

#include "../include/pteye_ioctl.h"

struct pteye_snapshot {
    int vma_count;
    unsigned long total_pages;
    struct pteye_page* pages;
    size_t page_count;
    size_t capacity;
    unsigned int levels;
    bool truncated;
};

struct pteye_context {
    __s32 target_pid;
    struct mutex lock;
    struct pteye_snapshot snapshot;
};

static int pteye_pte_entry(pte_t* pte, unsigned long addr, unsigned long end, struct mm_walk *walk) {
    struct pteye_page* page;
    struct pteye_snapshot* snapshot = walk->private;
    pte_t entry = ptep_get(pte);
    unsigned long raw_entry = pte_val(entry);

    if (!(raw_entry & _PAGE_PRESENT)) {
        return 0;
    }

    if (!(raw_entry & _PAGE_LEAF)) {
        return 0;
    }

    if (!(pte_user(entry))) {
        return 0;
    }

    if (snapshot->page_count >= snapshot->capacity) {
        snapshot->truncated = true;
        return 1;
    }

    page = &snapshot->pages[snapshot->page_count];
    page->vaddr = addr;
    page->pfn = pte_pfn(entry);
    page->flags = raw_entry & ((1 << 8) - 1);

    snapshot->page_count += 1;

    return 0;
}

static const struct mm_walk_ops pteye_walk_ops = {
    .pte_entry = pteye_pte_entry,
    .walk_lock = PGWALK_RDLOCK,
};

static int pteye_capture_snapshot(__s32 target_pid, struct pteye_snapshot *snapshot) {
    struct pid* pid;
    struct task_struct* task;
    struct mm_struct* mm;
    int err;

    if (!capable(CAP_SYS_PTRACE)) {
        return -EPERM;
    }

    pid = find_get_pid(target_pid);
    if (pid == NULL) {
        return -ESRCH;
    }

    task = get_pid_task(pid, PIDTYPE_PID);
    put_pid(pid);

    if (task == NULL) {
        return -ESRCH;
    }

    mm = get_task_mm(task);
    put_task_struct(task);

    if (mm == NULL) {
        return -ENXIO;
    }

    snapshot->capacity = PTEYE_MAX_PAGES;
    snapshot->page_count = 0;
    snapshot->truncated = false;

    snapshot->pages = kvcalloc(snapshot->capacity, sizeof(*snapshot->pages), GFP_KERNEL);
    if (snapshot->pages == NULL) {
        mmput(mm);
        return -ENOMEM;
    }

    if (pgtable_l5_enabled) {
        snapshot->levels = 5;
    } else if (pgtable_l4_enabled) {
        snapshot->levels = 4;
    } else {
        snapshot->levels = 3;
    }

    mmap_read_lock(mm);
    snapshot->vma_count = mm->map_count;
    snapshot->total_pages = mm->total_vm;

    err = walk_page_range(
        mm,
        0,
        mm->task_size,
        &pteye_walk_ops,
        snapshot
    );

    mmap_read_unlock(mm);

    mmput(mm);

    if (err < 0) {
        kvfree(snapshot->pages);
        snapshot->pages = NULL;
        return err;
    }

    return 0;
}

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
    kvfree(p_context->snapshot.pages);
    kfree(p_context);
    f->private_data = NULL;

    printk(KERN_INFO "PTEye: the gates are closed\n");
    return 0;
}

static ssize_t pteye_read(struct file *f, char __user *buf, size_t count, loff_t *ppos) {
    if (!capable(CAP_SYS_PTRACE)) {
        return -EPERM;
    }

    struct pteye_context* p_context = f->private_data;

    struct pteye_header header = {0};
    struct pteye_snapshot snapshot;
    __s32 pid;

    mutex_lock(&p_context->lock);
    pid = p_context->target_pid;
    snapshot = p_context->snapshot;
    mutex_unlock(&p_context->lock);

    if (pid == 0) {
        return -ENODATA;
    }

    if (*ppos < 0) {
        return -EINVAL;
    }

    header.magic = PTEYE_MAGIC;
    header.version = PTEYE_ABI_VERSION;
    header.pid = pid;
    header.levels = snapshot.levels;
    header.page_size = PAGE_SIZE;
    header.total_pages = snapshot.total_pages;
    header.page_count = snapshot.page_count;
    header.vma_count = snapshot.vma_count;
    header.truncated = snapshot.truncated;

    size_t header_size = sizeof(header);
    size_t pages_size = header.page_count * sizeof(*snapshot.pages);

    if (*ppos < header_size) {
        return simple_read_from_buffer(
            buf,
            count,
            ppos,
            &header,
            header_size
        );
    }

    loff_t pages_pos = *ppos - header_size;

    ssize_t res = simple_read_from_buffer(
        buf,
        count,
        &pages_pos,
        snapshot.pages,
        pages_size
    );

    if (res > 0) {
        *ppos = header_size + pages_pos;
    }

    return res;
}

static long pteye_ioctl(struct file *f, unsigned int cmd, unsigned long arg) {
    struct pteye_context* p_context = f->private_data;
    __s32 pid;
    int err;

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

            err = pteye_capture_snapshot(pid, &p_context->snapshot);
            if (err != 0) {
                mutex_unlock(&p_context->lock);
                return err;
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
MODULE_VERSION("0.6.0");
