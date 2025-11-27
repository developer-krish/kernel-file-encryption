#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/file.h>
#include <linux/uaccess.h>
#include <linux/moduleparam.h>
#include <linux/ftrace.h>
#include <linux/kprobes.h>
#include <linux/syscalls.h>
#include <linux/version.h>
#include <linux/namei.h>
#include <linux/slab.h>
#include <linux/limits.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Parshuram Team");
MODULE_DESCRIPTION("Kernel-based XOR Encryption & Secure Shredding Module");

// --- CONFIGURATION ---
static char *target_dir = "/home/vboxuser/secret_folder";
module_param(target_dir, charp, 0644);
MODULE_PARM_DESC(target_dir, "The directory to encrypt and shred files in");

// --- SYMBOL LOOKUP ---
typedef unsigned long (*kallsyms_lookup_name_t)(const char *name);
static kallsyms_lookup_name_t g_kallsyms_lookup_name;
static struct kprobe g_kp = { .symbol_name = "kallsyms_lookup_name" };

// --- POINTERS ---
static unsigned long *sys_call_table_ptr;
static asmlinkage long (*original_unlink)(const char __user *pathname);
static asmlinkage ssize_t (*original_vfs_write)(struct file *, const char __user *, size_t, loff_t *);
static asmlinkage ssize_t (*original_vfs_read)(struct file *, char __user *, size_t, loff_t *);

// --- HELPERS ---
static inline void write_cr0_forced(unsigned long val) {
    unsigned long __force_order;
    asm volatile("mov %0, %%cr0" : : "r" (val), "m" (__force_order));
}
static inline void unprotect_memory(void) {
    write_cr0_forced(read_cr0() & ~0x10000);
}
static inline void protect_memory(void) {
    write_cr0_forced(read_cr0() | 0x10000);
}

// --- XOR ENCRYPTION LOGIC ---
static void xor_cipher(char *data, size_t len) {
    char key = 0x5A; // Simple XOR Key
    size_t i;
    for (i = 0; i < len; i++) { data[i] ^= key; }
}

static char *get_path_from_file(struct file *file, char *tmp_path) {
    if (!file) { return NULL; }
    struct path path = file->f_path;
    path_get(&path);
    char *full_path = d_path(&path, tmp_path, PAGE_SIZE);
    path_put(&path);
    return full_path;
}

// --- HOOK: WRITE (ENCRYPT) ---
static asmlinkage ssize_t hooked_vfs_write(struct file *file, const char __user *buf, size_t count, loff_t *pos) {
    char *full_path;
    ssize_t ret;
    char *tmp_path = (char *)kmalloc(PAGE_SIZE, GFP_KERNEL);
    
    if (!tmp_path) return -ENOMEM;

    full_path = get_path_from_file(file, tmp_path);

    if (full_path && strncmp(full_path, target_dir, strlen(target_dir)) == 0) {
        char *kernel_buf = kmalloc(count, GFP_KERNEL);
        if (!kernel_buf) {
            kfree(tmp_path);
            return -ENOMEM;
        }

        if (copy_from_user(kernel_buf, buf, count)) {
            kfree(kernel_buf);
            kfree(tmp_path);
            return -EFAULT;
        }

        xor_cipher(kernel_buf, count); // Encrypt using XOR
        
        // Use kernel_write to bypass the hook loop
        ret = kernel_write(file, kernel_buf, count, pos);

        kfree(kernel_buf);
    } else {
        ret = original_vfs_write(file, buf, count, pos);
    }

    kfree(tmp_path);
    return ret;
}

// --- HOOK: READ (DECRYPT) ---
static asmlinkage ssize_t hooked_vfs_read(struct file *file, char __user *buf, size_t count, loff_t *pos) {
    ssize_t bytes_read;
    char *full_path;

    // Read raw data first
    bytes_read = original_vfs_read(file, buf, count, pos);
    if (bytes_read <= 0) return bytes_read;

    char *tmp_path = (char *)kmalloc(PAGE_SIZE, GFP_KERNEL);
    if (!tmp_path) return -ENOMEM;

    full_path = get_path_from_file(file, tmp_path);

    if (full_path && strncmp(full_path, target_dir, strlen(target_dir)) == 0) {
        char *kernel_buf = kmalloc(bytes_read, GFP_KERNEL);
        if (!kernel_buf) {
            kfree(tmp_path);
            return -ENOMEM;
        }

        if (copy_from_user(kernel_buf, buf, bytes_read)) {
            kfree(kernel_buf);
            kfree(tmp_path);
            return -EFAULT;
        }

        xor_cipher(kernel_buf, bytes_read); // Decrypt using XOR

        if (copy_to_user(buf, kernel_buf, bytes_read)) {
            kfree(kernel_buf);
            kfree(tmp_path);
            return -EFAULT;
        }
        kfree(kernel_buf);
    }

    kfree(tmp_path);
    return bytes_read;
}

// --- HOOK: SECURE SHREDDING ---
asmlinkage long hacked_unlink(const char __user *pathname) {
    char *kernel_filename = kzalloc(PATH_MAX, GFP_KERNEL);
    struct file *filp;
    loff_t pos = 0;
    char garbage_data = 0x00; 
    int i;
    struct kstat stat;

    if (!kernel_filename) return -ENOMEM;
    if (strncpy_from_user(kernel_filename, pathname, PATH_MAX) < 0) {
        kfree(kernel_filename);
        return original_unlink(pathname);
    }

    if (strstr(kernel_filename, target_dir) != NULL) {
        printk(KERN_INFO "EncryptFS: Intercepting deletion of %s\n", kernel_filename);
        filp = filp_open(kernel_filename, O_RDWR, 0);
        if (!IS_ERR(filp)) {
            vfs_getattr(&filp->f_path, &stat, STATX_SIZE, AT_STATX_SYNC_AS_STAT);
            if (stat.size > 0) {
                printk(KERN_INFO "EncryptFS: Shredding %lld bytes...\n", stat.size);
                for (i = 0; i < stat.size; i++) {
                    kernel_write(filp, &garbage_data, 1, &pos);
                }
                printk(KERN_INFO "EncryptFS: Shredding complete.\n");
            }
            filp_close(filp, NULL);
        }
    }
    kfree(kernel_filename);
    return original_unlink(pathname);
}

// --- FTRACE HOOKS SETUP ---
static struct ftrace_hook {
    const char *name;
    void *function;
    void *original;
    struct ftrace_ops ops;
} hooks[] = {
    { "vfs_write", hooked_vfs_write, &original_vfs_write },
    { "vfs_read",  hooked_vfs_read,  &original_vfs_read  },
};

static void notrace fh_ftrace_thunk(unsigned long ip, unsigned long parent_ip, struct ftrace_ops *ops, struct ftrace_regs *fregs) {
    struct pt_regs *regs = ftrace_get_regs(fregs);
    struct ftrace_hook *hook = container_of(ops, struct ftrace_hook, ops);
    if (!within_module(parent_ip, THIS_MODULE)) {
        regs->ip = (unsigned long) hook->function;
    }
}

static int __init encryption_init(void) {
    int err;
    int i;
    err = register_kprobe(&g_kp);
    if (err < 0) return err;
    g_kallsyms_lookup_name = (kallsyms_lookup_name_t) g_kp.addr;
    unregister_kprobe(&g_kp);

    for (i = 0; i < ARRAY_SIZE(hooks); i++) {
        unsigned long hook_address = g_kallsyms_lookup_name(hooks[i].name);
        if (!hook_address) return -ENOENT;
        *((unsigned long*) hooks[i].original) = hook_address;
        hooks[i].ops.func = fh_ftrace_thunk;
        hooks[i].ops.flags = FTRACE_OPS_FL_SAVE_REGS | FTRACE_OPS_FL_RECURSION | FTRACE_OPS_FL_IPMODIFY;
        err = ftrace_set_filter_ip(&hooks[i].ops, hook_address, 0, 0);
        if (err) return err;
        err = register_ftrace_function(&hooks[i].ops);
        if (err) return err;
    }

    sys_call_table_ptr = (unsigned long *)g_kallsyms_lookup_name("sys_call_table");
    if (!sys_call_table_ptr) return -EFAULT;

    unprotect_memory();
    original_unlink = (void *)sys_call_table_ptr[__NR_unlink];
    sys_call_table_ptr[__NR_unlink] = (unsigned long)hacked_unlink;
    protect_memory();
    printk(KERN_INFO "EncryptFS: XOR Module loaded.\n");
    return 0;
}

static void __exit encryption_exit(void) {
    int i;
    for (i = 0; i < ARRAY_SIZE(hooks); i++) {
        unregister_ftrace_function(&hooks[i].ops);
        ftrace_set_filter_ip(&hooks[i].ops, *((unsigned long*) hooks[i].original), 1, 0);
    }
    if (sys_call_table_ptr) {
        unprotect_memory();
        sys_call_table_ptr[__NR_unlink] = (unsigned long)original_unlink;
        protect_memory();
    }
    printk(KERN_INFO "EncryptFS: Module unloaded.\n");
}

module_init(encryption_init);
module_exit(encryption_exit);
