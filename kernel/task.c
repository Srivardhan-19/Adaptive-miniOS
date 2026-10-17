#include "kernel.h"

#define MAX_TASKS 16
#define TASK_STACK_BYTES 4096
#define DEFAULT_QUANTUM_TICKS 5
#define MAX_QUANTUM_TICKS 100

struct task {
	struct task_info info;
	u32 saved_stack;
	task_entry_t entry;
	void *argument;
};

static struct task tasks[MAX_TASKS];
static u32 tasks_used;
static u32 current_index;
static u32 quantum_remaining;
static u32 configured_quantum;
static u32 scheduling_decisions;
static u32 context_switches;

static u32 irq_save(void)
{
	u32 flags;
	__asm__ volatile ("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
	return flags;
}

static void irq_restore(u32 flags)
{
	__asm__ volatile ("pushl %0; popfl" : : "r"(flags) : "memory", "cc");
}

static void copy_name(char destination[TASK_NAME_LENGTH], const char *source)
{
	u32 i;
	for (i = 0; i + 1 < TASK_NAME_LENGTH && source[i]; i++)
		destination[i] = source[i];
	destination[i] = '\0';
	for (i++; i < TASK_NAME_LENGTH; i++)
		destination[i] = '\0';
}

static u32 *make_initial_stack(void *stack_memory)
{
	u32 *stack = (u32 *)((u32)stack_memory + TASK_STACK_BYTES);
	*--stack = 0x202; /* EFLAGS: reserved bit and interrupts enabled. */
	*--stack = 0x08;  /* Kernel code segment. */
	*--stack = (u32)task_bootstrap;
	*--stack = 0; /* EAX */
	*--stack = 0; /* ECX */
	*--stack = 0; /* EDX */
	*--stack = 0; /* EBX */
	*--stack = 0; /* Saved ESP slot consumed by popal. */
	*--stack = 0; /* EBP */
	*--stack = 0; /* ESI */
	*--stack = 0; /* EDI */
	*--stack = 0x10; /* DS */
	*--stack = 0x10; /* ES */
	*--stack = 0x10; /* FS */
	*--stack = 0x10; /* GS */
	return stack;
}

void scheduler_init(void)
{
	u32 i;
	for (i = 0; i < MAX_TASKS; i++) {
		tasks[i].info.id = i;
		tasks[i].info.state = TASK_TERMINATED;
		tasks[i].info.name[0] = '\0';
		tasks[i].saved_stack = 0;
		tasks[i].entry = (task_entry_t)0;
		tasks[i].argument = (void *)0;
		tasks[i].info.cpu_ticks = 0;
		tasks[i].info.waiting_ticks = 0;
		tasks[i].info.yields = 0;
		tasks[i].info.selections = 0;
	}
	tasks_used = 1;
	current_index = 0;
	configured_quantum = DEFAULT_QUANTUM_TICKS;
	quantum_remaining = configured_quantum;
	scheduling_decisions = 0;
	context_switches = 0;
	tasks[0].info.id = 0;
	tasks[0].info.state = TASK_RUNNING;
	copy_name(tasks[0].info.name, "console");
	tasks[0].info.selections = 1;
}

int task_create(const char *name, task_entry_t entry, void *argument, u32 *id_out)
{
	u32 flags = irq_save();
	u32 index;
	void *stack_memory;
	if (!entry || tasks_used >= MAX_TASKS) {
		irq_restore(flags);
		return 0;
	}
	stack_memory = kmalloc(TASK_STACK_BYTES);
	if (!stack_memory) {
		irq_restore(flags);
		return 0;
	}
	index = tasks_used++;
	tasks[index].info.id = index;
	tasks[index].info.state = TASK_READY;
	copy_name(tasks[index].info.name, name);
	tasks[index].info.cpu_ticks = 0;
	tasks[index].info.waiting_ticks = 0;
	tasks[index].info.yields = 0;
	tasks[index].info.selections = 0;
	tasks[index].saved_stack = (u32)make_initial_stack(stack_memory);
	tasks[index].entry = entry;
	tasks[index].argument = argument;
	if (id_out)
		*id_out = index;
	irq_restore(flags);
	return 1;
}

int task_kill(u32 id)
{
	u32 flags = irq_save();
	if (id == 0 || id >= tasks_used ||
	    tasks[id].info.state == TASK_TERMINATED || id == current_index) {
		irq_restore(flags);
		return 0;
	}
	tasks[id].info.state = TASK_TERMINATED;
	irq_restore(flags);
	return 1;
}

static u32 schedule_next(u32 saved_stack, int force)
{
	struct task *current = &tasks[current_index];
	u32 old_index = current_index;
	u32 step;
	u32 next_index = MAX_TASKS;
	if (current->info.state == TASK_RUNNING) {
		current->saved_stack = saved_stack;
		if (!force && quantum_remaining > 1) {
			quantum_remaining--;
			return saved_stack;
		}
		current->info.state = TASK_READY;
	}
	scheduling_decisions++;
	for (step = 1; step <= tasks_used; step++) {
		u32 candidate = (old_index + step) % tasks_used;
		if (tasks[candidate].info.state == TASK_READY) {
			next_index = candidate;
			break;
		}
	}
	if (next_index == MAX_TASKS) {
		if (current->info.state == TASK_READY) {
			current->info.state = TASK_RUNNING;
			current->info.selections++;
			quantum_remaining = configured_quantum;
			return saved_stack;
		}
		/* The permanent console task always remains available as a fallback. */
		next_index = 0;
	}
	if (current->info.state == TASK_RUNNING)
		current->info.state = TASK_READY;
	current_index = next_index;
	tasks[next_index].info.state = TASK_RUNNING;
	tasks[next_index].info.selections++;
	quantum_remaining = configured_quantum;
	if (next_index == old_index)
		return saved_stack;
	context_switches++;
	return tasks[next_index].saved_stack;
}

u32 scheduler_timer_tick(u32 saved_stack)
{
	u32 i;
	struct task *current = &tasks[current_index];
	if (current->info.state == TASK_RUNNING)
		current->info.cpu_ticks++;
	for (i = 0; i < tasks_used; i++) {
		if (tasks[i].info.state == TASK_READY)
			tasks[i].info.waiting_ticks++;
	}
	return schedule_next(saved_stack, 0);
}

u32 scheduler_reschedule(u32 saved_stack)
{
	return schedule_next(saved_stack, 1);
}

void task_yield(void)
{
	u32 flags = irq_save();
	if (tasks[current_index].info.state == TASK_RUNNING)
		tasks[current_index].info.yields++;
	irq_restore(flags);
	__asm__ volatile ("int $0x30" : : : "memory");
}

void task_exit(void)
{
	u32 flags = irq_save();
	tasks[current_index].info.state = TASK_TERMINATED;
	irq_restore(flags);
	__asm__ volatile ("int $0x30" : : : "memory");
	for (;;)
		__asm__ volatile ("cli; hlt");
}

void task_bootstrap(void)
{
	task_entry_t entry = tasks[current_index].entry;
	void *argument = tasks[current_index].argument;
	entry(argument);
	task_exit();
}

u32 task_count(void)
{
	return tasks_used;
}

int task_get_info(u32 index, struct task_info *info)
{
	u32 flags = irq_save();
	if (index >= tasks_used) {
		irq_restore(flags);
		return 0;
	}
	*info = tasks[index].info;
	irq_restore(flags);
	return 1;
}

void scheduler_get_info(struct scheduler_info *info)
{
	u32 flags = irq_save();
	info->decisions = scheduling_decisions;
	info->context_switches = context_switches;
	info->quantum_ticks = configured_quantum;
	info->current_task_id = tasks[current_index].info.id;
	irq_restore(flags);
}

int scheduler_set_quantum(u32 ticks)
{
	u32 flags;
	if (ticks == 0 || ticks > MAX_QUANTUM_TICKS)
		return 0;
	flags = irq_save();
	configured_quantum = ticks;
	if (quantum_remaining > configured_quantum)
		quantum_remaining = configured_quantum;
	irq_restore(flags);
	return 1;
}
