#ifndef ADAPTIVEOS_KERNEL_H
#define ADAPTIVEOS_KERNEL_H

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed int i32;

#define PACKED __attribute__((packed))

#define TASK_NAME_LENGTH 16
#define MAX_TASKS 16

enum task_state {
	TASK_READY,
	TASK_RUNNING,
	TASK_BLOCKED,
	TASK_TERMINATED
};

enum scheduler_policy {
	SCHEDULER_ROUND_ROBIN,
	SCHEDULER_ADAPTIVE,
	SCHEDULER_PRIORITY_RR
};

struct task_info {
	u32 id;
	enum task_state state;
	char name[TASK_NAME_LENGTH];
	u32 cpu_ticks;
	u32 waiting_ticks;
	u32 yields;
	u32 selections;
	u32 quantum_ticks;
	u32 recent_cpu_ticks;
	u32 recent_yield_percent;
	u32 sleep_ticks_remaining;
	u32 priority;
	u32 effective_priority;
};

struct scheduler_info {
	u32 decisions;
	u32 context_switches;
	u32 quantum_ticks;
	u32 current_task_id;
	u32 current_quantum_ticks;
	u32 adaptive_adjustments;
	enum scheduler_policy policy;
};

typedef void (*task_entry_t)(void *argument);

void console_clear(void);
void console_write(const char *text);
void console_write_dec(u32 value);
void console_putc(char ch);
void serial_write(const char *text);
void serial_write_hex(u32 value);
void serial_write_dec(u32 value);
int serial_read_nonblocking(char *value);
void interrupts_init(void);
void timer_init(void);
u32 timer_interrupt(u32 saved_stack);
u32 timer_ticks(void);
void performance_stats_reset(void);
void scheduler_init(void);
u32 scheduler_timer_tick(u32 saved_stack);
u32 scheduler_reschedule(u32 saved_stack);
int task_create(const char *name, task_entry_t entry, void *argument, u32 *id_out);
int task_kill(u32 id);
void task_yield(void);
void task_sleep_ticks(u32 ticks);
void task_wait_for_timer(void);
void task_exit(void);
u32 task_count(void);
int task_get_info(u32 index, struct task_info *info);
void scheduler_get_info(struct scheduler_info *info);
void scheduler_reset_stats(void);
int scheduler_set_quantum(u32 ticks);
int scheduler_set_policy(enum scheduler_policy policy);
int task_set_priority(u32 id, u32 priority);
void task_bootstrap(void);
void exception_dispatch(u32 vector, u32 error);
void memory_init(u32 multiboot_magic, u32 multiboot_info);
void memory_get_stats(u32 *managed_bytes, u32 *used_bytes, u32 *free_bytes);
void *kmalloc(u32 bytes);
void resource_lab_init(void);
int resource_lab_configure(u32 processes, u32 resource_types);
int resource_lab_set_total(u32 resource, u32 instances);
int resource_lab_set_maximum(u32 process, u32 resource, u32 units);
int resource_lab_set_allocation(u32 process, u32 resource, u32 units);
void resource_lab_show(void);
int resource_lab_check_graph(void);
int resource_lab_check_banker(void);
void shell_run(void);

#endif
