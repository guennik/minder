// SPDX-License-Identifier: GPL-2.0-only
/*
 * Minder Binder IPC - Unexported Kernel Symbol Resolver
 */

#define pr_fmt(fmt) "minder: " fmt

#include "compat.h"
#include "kdeps.h"

#include <linux/compiler_types.h>
#include <linux/kprobes.h>
#include <linux/sched/mm.h>
#include <linux/sched/task.h>
#include <linux/task_work.h>
#include <linux/fdtable.h>
#include <linux/pid.h>
#include <linux/pid_namespace.h>
#include <linux/ipc_namespace.h>
#include <linux/file.h>
#include <linux/uaccess.h>
#if defined(CONFIG_X86_KERNEL_IBT) && defined(CONFIG_X86_64)
#include <asm/cpufeature.h>
#include <asm/ibt.h>
#elif defined(CONFIG_ARM64_BTI_KERNEL) && defined(CONFIG_ARM64)
#include <asm/cpufeature.h>
#endif

#ifndef __nocfi
#define __nocfi
#endif

typedef unsigned long (*minder_kallsyms_fn_t)(const char *name);

#if MINDER_SEC_BINDER_USES_CRED
typedef int (*fn_sec_mgr_t)(const struct cred *mgr);
typedef int (*fn_sec_txn_t)(const struct cred *from, const struct cred *to);
typedef int (*fn_sec_txb_t)(const struct cred *from, const struct cred *to);
typedef int (*fn_sec_txf_t)(const struct cred *from, const struct cred *to,
			    const struct file *file);
#else
typedef int (*fn_sec_mgr_t)(struct task_struct *mgr);
typedef int (*fn_sec_txn_t)(struct task_struct *from, struct task_struct *to);
typedef int (*fn_sec_txb_t)(struct task_struct *from, struct task_struct *to);
typedef int (*fn_sec_txf_t)(struct task_struct *from, struct task_struct *to,
			    struct file *file);
#endif

typedef struct file *(*fn_file_close_fd_t)(unsigned int fd);
typedef int (*fn_close_fd_get_file_t)(unsigned int fd, struct file **res);
typedef int (*fn_task_work_add_t)(struct task_struct *task,
				  struct callback_head *twork,
				  enum task_work_notify_mode mode);
#if MINDER_HAS_ZAP_PAGE_RANGE_SINGLE
struct zap_details;
typedef void (*fn_zap_single_t)(struct vm_area_struct *vma,
				unsigned long address,
				unsigned long size,
				struct zap_details *details);
#else
struct mmu_gather;
typedef void (*fn_zap_range_t)(struct vm_area_struct *vma,
			       unsigned long address,
			       unsigned long size);
#endif
typedef void (*fn_put_ipc_ns_t)(struct ipc_namespace *ns);

static minder_kallsyms_fn_t g_kallsyms_lookup;

static fn_sec_mgr_t g_sec_mgr;
static fn_sec_txn_t g_sec_txn;
static fn_sec_txb_t g_sec_txb;
static fn_sec_txf_t g_sec_txf;

static fn_file_close_fd_t g_file_close_fd;
static fn_close_fd_get_file_t g_close_fd_get_file;
static fn_task_work_add_t g_task_work_add;

#if MINDER_HAS_ZAP_PAGE_RANGE_SINGLE
static fn_zap_single_t g_zap_single;
#else
static fn_zap_range_t g_zap_range;
#endif
static struct ipc_namespace *g_init_ipc_ns;
static fn_put_ipc_ns_t g_put_ipc_ns;

static inline bool minder_ibt_active(void)
{
#if defined(CONFIG_X86_KERNEL_IBT) && defined(CONFIG_X86_64)
	return boot_cpu_has(X86_FEATURE_IBT);
#else
	return false;
#endif
}

static void *minder_adjust_kprobe_addr(void *addr)
{
#if defined(CONFIG_X86_KERNEL_IBT) && defined(CONFIG_X86_64)
	if (addr && ENDBR_INSN_SIZE > 0) {
		u32 prev_insn = 0;
		const u8 *entry = (const u8 *)addr - ENDBR_INSN_SIZE;

		if (copy_from_kernel_nofault(&prev_insn, entry,
					     sizeof(prev_insn)) == 0 &&
		    __is_endbr(prev_insn))
			return (void *)entry;
	}
#endif
	return addr;
}

#if defined(CONFIG_ARM64_BTI_KERNEL) && defined(CONFIG_ARM64)
/* ARMv8.5-A BTI c / BTI jc / PACIASP / PACIBSP indirect-call landing pads */
#define MINDER_ARM64_INSN_BTI_C		0xd503245fU
#define MINDER_ARM64_INSN_BTI_JC	0xd50324dfU
#define MINDER_ARM64_INSN_PACIASP	0xd503233fU
#define MINDER_ARM64_INSN_PACIBSP	0xd503237fU

static inline bool minder_arm64_is_bti_target(u32 insn)
{
	return insn == MINDER_ARM64_INSN_BTI_C ||
	       insn == MINDER_ARM64_INSN_BTI_JC ||
	       insn == MINDER_ARM64_INSN_PACIASP ||
	       insn == MINDER_ARM64_INSN_PACIBSP;
}
#endif

static void *minder_validate_indirect_fn(void *addr, const char *name)
{
	if (!addr)
		return NULL;
#if defined(CONFIG_X86_KERNEL_IBT) && defined(CONFIG_X86_64)
	if (minder_ibt_active()) {
		u32 first_insn = 0;

		if (copy_from_kernel_nofault(&first_insn, addr,
					     sizeof(first_insn)) != 0 ||
		    first_insn != gen_endbr()) {
			pr_info("skipping IBT-sealed indirect hook '%s' (no ENDBR64)\n",
				name);
			return NULL;
		}
	}
#elif defined(CONFIG_ARM64_BTI_KERNEL) && defined(CONFIG_ARM64)
	if (system_supports_bti()) {
		__le32 raw_insn = 0;

		if (copy_from_kernel_nofault(&raw_insn, addr,
					     sizeof(raw_insn)) != 0 ||
		    !minder_arm64_is_bti_target(le32_to_cpu(raw_insn))) {
			pr_info("skipping non-BTI indirect hook '%s' (no BTI/PAC landing pad)\n",
				name);
			return NULL;
		}
	}
#else
	(void)name;
#endif
	return addr;
}

static void *lookup_kprobe_fn(const char *name)
{
#ifdef CONFIG_KPROBES
	struct kprobe kp;
	void *addr;
	int rc;

	memset(&kp, 0, sizeof(kp));
	kp.symbol_name = name;
	rc = register_kprobe(&kp);
	if (rc != 0)
		return NULL;

	addr = minder_adjust_kprobe_addr(kp.addr);
	unregister_kprobe(&kp);
	return minder_validate_indirect_fn(addr, name);
#else
	(void)name;
	return NULL;
#endif
}

static void * __nocfi lookup_fn(const char *name)
{
	if (g_kallsyms_lookup) {
		void *addr = (void *)g_kallsyms_lookup(name);

		return minder_validate_indirect_fn(addr, name);
	}
	return lookup_kprobe_fn(name);
}

static void * __nocfi lookup_data(const char *name)
{
	if (!g_kallsyms_lookup)
		return NULL;
	return (void *)g_kallsyms_lookup(name);
}

int minder_kdeps_init(void)
{
	g_kallsyms_lookup =
		(minder_kallsyms_fn_t)lookup_kprobe_fn("kallsyms_lookup_name");
	if (!g_kallsyms_lookup)
		pr_info("kallsyms_lookup_name unavailable or IBT-sealed; using per-symbol kprobe fallback\n");

	g_sec_mgr = (fn_sec_mgr_t)lookup_fn("security_binder_set_context_mgr");
	g_sec_txn = (fn_sec_txn_t)lookup_fn("security_binder_transaction");
	g_sec_txb = (fn_sec_txb_t)lookup_fn("security_binder_transfer_binder");
	g_sec_txf = (fn_sec_txf_t)lookup_fn("security_binder_transfer_file");

	g_file_close_fd = (fn_file_close_fd_t)lookup_fn("file_close_fd");
	if (!g_file_close_fd)
		g_close_fd_get_file =
			(fn_close_fd_get_file_t)lookup_fn("close_fd_get_file");

	g_task_work_add = (fn_task_work_add_t)lookup_fn("task_work_add");

#if MINDER_HAS_ZAP_PAGE_RANGE_SINGLE
	g_zap_single = (fn_zap_single_t)lookup_fn("zap_page_range_single");
#else
	g_zap_range = (fn_zap_range_t)lookup_fn("zap_page_range");
#endif

	g_init_ipc_ns = (struct ipc_namespace *)lookup_data("init_ipc_ns");
	g_put_ipc_ns = (fn_put_ipc_ns_t)lookup_fn("put_ipc_ns");

	return 0;
}

#if !MINDER_SEC_BINDER_USES_CRED
static inline struct task_struct *cred_task_fallback(const struct cred *c)
{
	(void)c;
	return current;
}
#endif

int __nocfi minder_kdep_security_binder_set_context_mgr(const struct cred *mgr)
{
#ifdef CONFIG_SECURITY
	if (!g_sec_mgr)
		return 0;
#if MINDER_SEC_BINDER_USES_CRED
	return g_sec_mgr(mgr);
#else
	return g_sec_mgr(cred_task_fallback(mgr));
#endif
#else
	(void)mgr;
	return 0;
#endif
}

int __nocfi minder_kdep_security_binder_transaction(const struct cred *from,
						    const struct cred *to)
{
#ifdef CONFIG_SECURITY
	if (!g_sec_txn)
		return 0;
#if MINDER_SEC_BINDER_USES_CRED
	return g_sec_txn(from, to);
#else
	(void)from;
	(void)to;
	return 0;
#endif
#else
	(void)from;
	(void)to;
	return 0;
#endif
}

int __nocfi minder_kdep_security_binder_transfer_binder(const struct cred *from,
							const struct cred *to)
{
#ifdef CONFIG_SECURITY
	if (!g_sec_txb)
		return 0;
#if MINDER_SEC_BINDER_USES_CRED
	return g_sec_txb(from, to);
#else
	(void)from;
	(void)to;
	return 0;
#endif
#else
	(void)from;
	(void)to;
	return 0;
#endif
}

int __nocfi minder_kdep_security_binder_transfer_file(const struct cred *from,
						      const struct cred *to,
						      const struct file *file)
{
#ifdef CONFIG_SECURITY
	if (!g_sec_txf)
		return 0;
#if MINDER_SEC_BINDER_USES_CRED
	return g_sec_txf(from, to, file);
#else
	(void)from;
	(void)to;
	(void)file;
	return 0;
#endif
#else
	(void)from;
	(void)to;
	(void)file;
	return 0;
#endif
}

bool minder_kdep_has_close_fd_get_file(void)
{
	return g_file_close_fd != NULL || g_close_fd_get_file != NULL;
}

struct file * __nocfi minder_kdep_close_fd_get_file(unsigned int fd)
{
	if (g_file_close_fd)
		return g_file_close_fd(fd);
	if (g_close_fd_get_file) {
		struct file *f = NULL;
		if (g_close_fd_get_file(fd, &f) == 0)
			return f;
	}
	return NULL;
}

int __nocfi minder_kdep_task_work_add(struct task_struct *task,
				      struct callback_head *twork,
				      enum task_work_notify_mode mode)
{
	if (!g_task_work_add)
		return -ENOSYS;
	return g_task_work_add(task, twork, mode);
}

bool minder_kdep_can_zap_pages(void)
{
#if MINDER_HAS_ZAP_PAGE_RANGE_SINGLE
	return g_zap_single != NULL;
#else
	return g_zap_range != NULL;
#endif
}

void __nocfi minder_kdep_zap_page_range_single(struct vm_area_struct *vma,
					       unsigned long address,
					       unsigned long size)
{
#if MINDER_HAS_ZAP_PAGE_RANGE_SINGLE
	if (g_zap_single)
		g_zap_single(vma, address, size, NULL);
#else
	if (g_zap_range)
		g_zap_range(vma, address, size);
#endif
}

void minder_kdep_mmput_async(struct mm_struct *mm)
{
	if (!mm)
		return;
	mmput_async(mm);
}

pid_t minder_kdep_task_tgid_nr_ns(struct task_struct *tsk,
				  struct pid_namespace *ns)
{
	if (!tsk)
		return 0;
	/*
	 * task_tgid_nr_ns() is a static inline calling the exported
	 * __task_pid_nr_ns() symbol — no dynamic lookup or IBT indirect call
	 * is needed, and PID namespaces (e.g. LXC/Waydroid) always resolve
	 * accurately instead of falling back to init_pid_ns host PIDs.
	 */
	return task_tgid_nr_ns(tsk, ns);
}

bool minder_kdep_has_ipc_ns(void)
{
	return g_init_ipc_ns != NULL && g_put_ipc_ns != NULL;
}

struct ipc_namespace *minder_kdep_init_ipc_ns(void)
{
	return g_init_ipc_ns;
}

void __nocfi minder_kdep_put_ipc_ns(struct ipc_namespace *ns)
{
	if (ns && g_put_ipc_ns)
		g_put_ipc_ns(ns);
}
