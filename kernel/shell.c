#include "kernel.h"

#define INPUT_CAPACITY 128
#define HISTORY_CAPACITY 8

static char input[INPUT_CAPACITY];
static char history[HISTORY_CAPACITY][INPUT_CAPACITY];
static char history_draft[INPUT_CAPACITY];
static u32 history_head;
static u32 history_count;

static void cpu_worker(void *argument)
{
	volatile u32 work = (u32)argument;
	for (;;)
		work++;
}

static void yielding_worker(void *argument)
{
	volatile u32 work = (u32)argument;
	for (;;) {
		work++;
		task_yield();
	}
}

static void sleeping_worker(void *argument)
{
	u32 interval = (u32)argument;
	if (interval == 0)
		interval = 10;
	for (;;)
		task_sleep_ticks(interval);
}

static void finite_worker(void *argument)
{
	volatile u32 work = (u32)argument;
	u32 i;
	for (i = 0; i < 20000000; i++)
		work++;
}

static int strings_equal(const char *left, const char *right)
{
	while (*left && *right && *left == *right) {
		left++;
		right++;
	}
	return *left == '\0' && *right == '\0';
}

static void copy_text(char *destination, const char *source)
{
	u32 i = 0;
	while (i + 1 < INPUT_CAPACITY && source[i]) {
		destination[i] = source[i];
		i++;
	}
	destination[i] = '\0';
}

static void remember_command(const char *command)
{
	u32 previous;
	if (!*command)
		return;
	if (history_count) {
		previous = (history_head + HISTORY_CAPACITY - 1) % HISTORY_CAPACITY;
		if (strings_equal(history[previous], command))
			return;
	}
	copy_text(history[history_head], command);
	history_head = (history_head + 1) % HISTORY_CAPACITY;
	if (history_count < HISTORY_CAPACITY)
		history_count++;
}

static void show_history_entry(const char *entry, u32 *length)
{
	u32 i;
	while (*length) {
		console_write("\b \b");
		(*length)--;
	}
	copy_text(input, entry);
	for (i = 0; input[i]; i++)
		console_putc(input[i]);
	*length = i;
}

static void navigate_history(int direction, u32 *length, u32 *position,
			     int *overflowed)
{
	u32 index;
	if (direction < 0) {
		if (*position >= history_count)
			return;
		if (*position == 0) {
			input[*length] = '\0';
			copy_text(history_draft, input);
		}
		(*position)++;
		index = (history_head + HISTORY_CAPACITY - *position) % HISTORY_CAPACITY;
		show_history_entry(history[index], length);
	} else {
		if (*position == 0)
			return;
		(*position)--;
		if (*position == 0) {
			show_history_entry(history_draft, length);
		} else {
			index = (history_head + HISTORY_CAPACITY - *position) % HISTORY_CAPACITY;
			show_history_entry(history[index], length);
		}
	}
	*overflowed = 0;
}

static char *next_word(char **cursor)
{
	char *word = *cursor;
	while (*word == ' ' || *word == '\t')
		word++;
	if (!*word) {
		*cursor = word;
		return (char *)0;
	}
	*cursor = word;
	while (**cursor && **cursor != ' ' && **cursor != '\t')
		(*cursor)++;
	if (**cursor) {
		**cursor = '\0';
		(*cursor)++;
	}
	return word;
}

static int parse_id(const char *text, u32 *value)
{
	u32 number = 0;
	if (!*text)
		return 0;
	while (*text) {
		if (*text < '0' || *text > '9' || number > (0xFFFFFFFFu - (u32)(*text - '0')) / 10)
			return 0;
		number = number * 10 + (u32)(*text - '0');
		text++;
	}
	*value = number;
	return 1;
}

static const char *state_name(enum task_state state)
{
	switch (state) {
	case TASK_READY: return "READY";
	case TASK_RUNNING: return "RUNNING";
	case TASK_BLOCKED: return "BLOCKED";
	case TASK_TERMINATED: return "TERMINATED";
	default: return "UNKNOWN";
	}
}

static u32 text_width(const char *text)
{
	u32 width = 0;
	while (text[width])
		width++;
	return width;
}

static u32 decimal_width(u32 value)
{
	u32 width = 1;
	while (value >= 10) {
		value /= 10;
		width++;
	}
	return width;
}

static void write_text_cell(const char *text, u32 width)
{
	u32 length = text_width(text);
	u32 i;
	console_write(text);
	for (i = length; i < width; i++)
		console_putc(' ');
}

static void write_right_text_cell(const char *text, u32 width)
{
	u32 length = text_width(text);
	while (length < width) {
		console_putc(' ');
		length++;
	}
	console_write(text);
}

static void write_number_cell(u32 value, u32 width)
{
	u32 digits = decimal_width(value);
	while (digits < width) {
		console_putc(' ');
		digits++;
	}
	console_write_dec(value);
}

static void command_help(void)
{
	console_write("Commands: help, clear, about, ticks, meminfo, tasks, spawn [cpu|yield|once|sleep], stop <id>, taskprio <id> <1..3>\n");
	console_write("Scheduler: yield, schedinfo, schedmode [rr|adaptive|priority], schedquantum [ticks], statsreset\n");
	console_write("Resources: resinit, restotal, resmax, resalloc, resinfo, rescheck [graph|banker]\n");
	console_write("spawn cpu runs CPU-bound; yield yields often; once exits; sleep blocks for 10 ticks.\n");
}

static void command_resource_init(char *process_text, char *resource_text)
{
	u32 processes, resources;
	if (!process_text || !resource_text || !parse_id(process_text, &processes) ||
	    !parse_id(resource_text, &resources) ||
	    !resource_lab_configure(processes, resources)) {
		console_write("Usage: resinit <processes 1..5> <resource-types 1..5>\n");
		return;
	}
	console_write("Resource scenario initialized; each resource type starts with one instance.\n");
}

static void command_resource_total(char *resource_text, char *units_text)
{
	u32 resource, units;
	int ok;
	if (!resource_text || !units_text || !parse_id(resource_text, &resource) ||
	    !parse_id(units_text, &units)) {
		console_write("Usage: restotal <resource-id> <instances 1..16>\n");
		return;
	}
	ok = resource_lab_set_total(resource, units);
	console_write(ok ? "Resource total updated.\n" :
		"Invalid resource or instance count; total must fit current claims and allocations.\n");
}

static void command_resource_cell(char *process_text, char *resource_text,
				  char *units_text, int set_maximum)
{
	u32 process, resource, units;
	int ok;
	if (!process_text || !resource_text || !units_text ||
	    !parse_id(process_text, &process) || !parse_id(resource_text, &resource) ||
	    !parse_id(units_text, &units)) {
		console_write(set_maximum ? "Usage: resmax <process-id> <resource-id> <maximum>\n" :
			"Usage: resalloc <process-id> <resource-id> <units>\n");
		return;
	}
	ok = set_maximum ? resource_lab_set_maximum(process, resource, units) :
		resource_lab_set_allocation(process, resource, units);
	console_write(ok ? (set_maximum ? "Maximum claim updated.\n" : "Allocation updated.\n") :
		"Invalid process/resource/value or allocation exceeds the declared maximum/total.\n");
}

static void command_meminfo(void)
{
	u32 managed;
	u32 used;
	u32 free_bytes;
	memory_get_stats(&managed, &used, &free_bytes);
	console_write("Kernel allocator arena (from Multiboot usable memory map):\n");
	console_write("  managed bytes: ");
	console_write_dec(managed);
	console_write("\n  allocated bytes: ");
	console_write_dec(used);
	console_write("\n  free bytes: ");
	console_write_dec(free_bytes);
	console_write("\n");
}

static void command_tasks(void)
{
	static const char *const headers[] = {
		"ID", "STATE", "SLEEP", "NAME", "CPU", "WAIT", "YIELDS", "SELECT", "Q", "PRI", "EFF", "CPU_AVG", "YIELD%"
	};
	struct task_info tasks[MAX_TASKS];
	u32 widths[13] = { 2, 5, 5, 4, 3, 4, 6, 6, 1, 3, 3, 7, 6 };
	u32 count = task_count();
	u32 i;
	if (count > MAX_TASKS)
		count = MAX_TASKS;
	for (i = 0; i < count; i++) {
		if (!task_get_info(i, &tasks[i]))
			continue;
		if (text_width(state_name(tasks[i].state)) > widths[1])
			widths[1] = text_width(state_name(tasks[i].state));
		if (text_width(tasks[i].name) > widths[3])
			widths[3] = text_width(tasks[i].name);
		if (decimal_width(tasks[i].id) > widths[0]) widths[0] = decimal_width(tasks[i].id);
		if (decimal_width(tasks[i].sleep_ticks_remaining) > widths[2]) widths[2] = decimal_width(tasks[i].sleep_ticks_remaining);
		if (decimal_width(tasks[i].cpu_ticks) > widths[4]) widths[4] = decimal_width(tasks[i].cpu_ticks);
		if (decimal_width(tasks[i].waiting_ticks) > widths[5]) widths[5] = decimal_width(tasks[i].waiting_ticks);
		if (decimal_width(tasks[i].yields) > widths[6]) widths[6] = decimal_width(tasks[i].yields);
		if (decimal_width(tasks[i].selections) > widths[7]) widths[7] = decimal_width(tasks[i].selections);
		if (decimal_width(tasks[i].quantum_ticks) > widths[8]) widths[8] = decimal_width(tasks[i].quantum_ticks);
		if (decimal_width(tasks[i].priority) > widths[9]) widths[9] = decimal_width(tasks[i].priority);
		if (decimal_width(tasks[i].effective_priority) > widths[10]) widths[10] = decimal_width(tasks[i].effective_priority);
		if (decimal_width(tasks[i].recent_cpu_ticks) > widths[11]) widths[11] = decimal_width(tasks[i].recent_cpu_ticks);
		if (decimal_width(tasks[i].recent_yield_percent) > widths[12]) widths[12] = decimal_width(tasks[i].recent_yield_percent);
	}
	for (i = 0; i < 13; i++) {
		if (i == 1 || i == 3)
			write_text_cell(headers[i], widths[i]);
		else
			write_right_text_cell(headers[i], widths[i]);
		console_putc(i == 12 ? '\n' : ' ');
	}
	for (i = 0; i < count; i++) {
		const char *state = state_name(tasks[i].state);
		write_number_cell(tasks[i].id, widths[0]); console_putc(' ');
		write_text_cell(state, widths[1]); console_putc(' ');
		write_number_cell(tasks[i].sleep_ticks_remaining, widths[2]); console_putc(' ');
		write_text_cell(tasks[i].name, widths[3]); console_putc(' ');
		write_number_cell(tasks[i].cpu_ticks, widths[4]); console_putc(' ');
		write_number_cell(tasks[i].waiting_ticks, widths[5]); console_putc(' ');
		write_number_cell(tasks[i].yields, widths[6]); console_putc(' ');
		write_number_cell(tasks[i].selections, widths[7]); console_putc(' ');
		write_number_cell(tasks[i].quantum_ticks, widths[8]); console_putc(' ');
		write_number_cell(tasks[i].priority, widths[9]); console_putc(' ');
		write_number_cell(tasks[i].effective_priority, widths[10]); console_putc(' ');
		write_number_cell(tasks[i].recent_cpu_ticks, widths[11]); console_putc(' ');
		write_number_cell(tasks[i].recent_yield_percent, widths[12]);
		console_putc('\n');
	}
}

static void command_scheduler_info(void)
{
	struct scheduler_info info;
	scheduler_get_info(&info);
	console_write("Policy: ");
	console_write(info.policy == SCHEDULER_ADAPTIVE ? "Adaptive\n" :
		info.policy == SCHEDULER_PRIORITY_RR ? "Priority Round Robin\n" : "Round Robin\n");
	console_write("Base quantum: ");
	console_write_dec(info.quantum_ticks);
	console_write(" ticks; current task quantum: ");
	console_write_dec(info.current_quantum_ticks);
	console_write(" ticks (10 ms per tick)\nScheduling decisions: ");
	console_write_dec(info.decisions);
	console_write("\nActual context switches: ");
	console_write_dec(info.context_switches);
	console_write("\nCurrent task ID: ");
	console_write_dec(info.current_task_id);
	console_write("\nAdaptive quantum adjustments: ");
	console_write_dec(info.adaptive_adjustments);
	console_write("\n");
}

static void command_scheduler_mode(char *argument)
{
	struct scheduler_info info;
	if (argument) {
		if (strings_equal(argument, "rr")) {
			scheduler_set_policy(SCHEDULER_ROUND_ROBIN);
		} else if (strings_equal(argument, "adaptive")) {
			scheduler_set_policy(SCHEDULER_ADAPTIVE);
		} else if (strings_equal(argument, "priority")) {
			scheduler_set_policy(SCHEDULER_PRIORITY_RR);
		} else {
			console_write("Usage: schedmode [rr|adaptive|priority]\n");
			return;
		}
	}
	scheduler_get_info(&info);
	console_write("Scheduler policy: ");
	console_write(info.policy == SCHEDULER_ADAPTIVE ? "Adaptive\n" :
		info.policy == SCHEDULER_PRIORITY_RR ? "Priority Round Robin\n" : "Round Robin\n");
}

static void command_task_priority(char *id_text, char *priority_text)
{
	u32 id, priority;
	if (!id_text || !priority_text || !parse_id(id_text, &id) ||
	    !parse_id(priority_text, &priority) || !task_set_priority(id, priority)) {
		console_write("Usage: taskprio <task-id> <1..3> (console priority is fixed)\n");
		return;
	}
	console_write("Task priority updated.\n");
}

static void command_scheduler_quantum(char *argument)
{
	struct scheduler_info info;
	u32 ticks;
	if (argument) {
		if (!parse_id(argument, &ticks) || !scheduler_set_quantum(ticks)) {
			console_write("Usage: schedquantum [1..100 ticks]\n");
			return;
		}
		console_write("Base scheduler quantum set to ");
		console_write_dec(ticks);
		console_write(" ticks.\n");
	}
	scheduler_get_info(&info);
	if (!argument) {
		console_write("Base scheduler quantum: ");
		console_write_dec(info.quantum_ticks);
		console_write(" ticks.\n");
	}
}

static void command_spawn(char *kind)
{
	u32 id;
	task_entry_t entry;
	const char *name;
	void *argument = (void *)0;
	if (!kind || strings_equal(kind, "cpu")) {
		entry = cpu_worker;
		name = "cpu";
	} else if (strings_equal(kind, "yield")) {
		entry = yielding_worker;
		name = "yield";
	} else if (strings_equal(kind, "once")) {
		entry = finite_worker;
		name = "once";
	} else if (strings_equal(kind, "sleep")) {
		entry = sleeping_worker;
		argument = (void *)10;
		name = "sleep";
	} else {
		console_write("Usage: spawn [cpu|yield|once|sleep]\n");
		return;
	}
	if (!task_create(name, entry, argument, &id)) {
		console_write("Could not create task (task limit or memory exhausted).\n");
		return;
	}
	console_write("Created task ");
	console_write_dec(id);
	console_write(" (");
	console_write(name);
	console_write(").\n");
}

static void command_stop(char *argument)
{
	u32 id;
	if (!argument || !parse_id(argument, &id)) {
		console_write("Usage: stop <task-id>\n");
		return;
	}
	if (task_kill(id)) {
		console_write("Task ");
		console_write_dec(id);
		console_write(" marked terminated. Its stack remains reserved until a future allocator phase.\n");
	} else {
		console_write("Cannot stop that task (invalid ID, console task, or already terminated).\n");
	}
}

static void run_command(char *command)
{
	char *end;
	char *cursor;
	char *verb;
	while (*command == ' ' || *command == '\t')
		command++;
	end = command;
	while (*end)
		end++;
	while (end > command && (end[-1] == ' ' || end[-1] == '\t'))
		*--end = '\0';
	if (*command == '\0')
		return;
	cursor = command;
	verb = next_word(&cursor);
	if (strings_equal(verb, "help") && !next_word(&cursor)) {
		command_help();
	} else if (strings_equal(verb, "clear") && !next_word(&cursor)) {
		console_clear();
	} else if (strings_equal(verb, "about") && !next_word(&cursor)) {
		console_write("AdaptiveOS 0.1 — educational kernel for x86 (32-bit)\n");
	} else if (strings_equal(verb, "ticks") && !next_word(&cursor)) {
		console_write("Timer ticks at 100 Hz: ");
		console_write_dec(timer_ticks());
		console_write("\n");
	} else if (strings_equal(verb, "meminfo") && !next_word(&cursor)) {
		command_meminfo();
	} else if (strings_equal(verb, "tasks") && !next_word(&cursor)) {
		command_tasks();
	} else if (strings_equal(verb, "spawn")) {
		char *kind = next_word(&cursor);
		if (!next_word(&cursor))
			command_spawn(kind);
		else
			console_write("Usage: spawn [cpu|yield|once|sleep]\n");
	} else if (strings_equal(verb, "stop")) {
		char *id = next_word(&cursor);
		if (!next_word(&cursor))
			command_stop(id);
		else
			console_write("Usage: stop <task-id>\n");
	} else if (strings_equal(verb, "taskprio")) {
		char *id = next_word(&cursor);
		char *priority = next_word(&cursor);
		if (!next_word(&cursor))
			command_task_priority(id, priority);
		else
			console_write("Usage: taskprio <task-id> <1..3>\n");
	} else if (strings_equal(verb, "resinit")) {
		char *processes = next_word(&cursor);
		char *resources = next_word(&cursor);
		if (!next_word(&cursor))
			command_resource_init(processes, resources);
		else
			console_write("Usage: resinit <processes 1..5> <resource-types 1..5>\n");
	} else if (strings_equal(verb, "restotal")) {
		char *resource = next_word(&cursor);
		char *instances = next_word(&cursor);
		if (!next_word(&cursor))
			command_resource_total(resource, instances);
		else
			console_write("Usage: restotal <resource-id> <instances 1..16>\n");
	} else if (strings_equal(verb, "resmax")) {
		char *process = next_word(&cursor);
		char *resource = next_word(&cursor);
		char *maximum = next_word(&cursor);
		if (!next_word(&cursor))
			command_resource_cell(process, resource, maximum, 1);
		else
			console_write("Usage: resmax <process-id> <resource-id> <maximum>\n");
	} else if (strings_equal(verb, "resalloc")) {
		char *process = next_word(&cursor);
		char *resource = next_word(&cursor);
		char *units = next_word(&cursor);
		if (!next_word(&cursor))
			command_resource_cell(process, resource, units, 0);
		else
			console_write("Usage: resalloc <process-id> <resource-id> <units>\n");
	} else if (strings_equal(verb, "resinfo") && !next_word(&cursor)) {
		resource_lab_show();
	} else if (strings_equal(verb, "rescheck")) {
		char *algorithm = next_word(&cursor);
		if (next_word(&cursor)) {
			console_write("Usage: rescheck [graph|banker]\n");
		} else if (algorithm && strings_equal(algorithm, "graph")) {
			if (!resource_lab_check_graph())
				console_write("No resource scenario; use resinit first.\n");
		} else if (algorithm && strings_equal(algorithm, "banker")) {
			if (!resource_lab_check_banker())
				console_write("No resource scenario; use resinit first.\n");
		} else {
			console_write("Usage: rescheck [graph|banker]\n");
		}
	} else if (strings_equal(verb, "yield") && !next_word(&cursor)) {
		task_yield();
		console_write("Console task yielded the CPU.\n");
	} else if (strings_equal(verb, "schedinfo") && !next_word(&cursor)) {
		command_scheduler_info();
	} else if (strings_equal(verb, "statsreset") && !next_word(&cursor)) {
		performance_stats_reset();
		console_write("Timer, scheduler, and per-task counters reset; tasks and policy preserved.\n");
	} else if (strings_equal(verb, "schedmode")) {
		char *mode = next_word(&cursor);
		if (!next_word(&cursor))
			command_scheduler_mode(mode);
		else
			console_write("Usage: schedmode [rr|adaptive|priority]\n");
	} else if (strings_equal(verb, "schedquantum")) {
		char *ticks = next_word(&cursor);
		if (!next_word(&cursor))
			command_scheduler_quantum(ticks);
		else
			console_write("Usage: schedquantum [1..100 ticks]\n");
	} else {
		console_write("Unknown command: ");
		console_write(command);
		console_write(". Type 'help' for available commands.\n");
	}
}

static void submit_line(u32 length, int overflowed)
{
	console_write("\n");
	if (overflowed) {
		console_write("Input too long (maximum 127 characters).\n");
	} else {
		input[length] = '\0';
		remember_command(input);
		run_command(input);
	}
	console_write("adaptiveos> ");
}

void shell_run(void)
{
	u32 length = 0;
	int overflowed = 0;
	int previous_was_cr = 0;
	int escape_state = 0;
	u32 history_position = 0;
	char ch;
	console_write("Type 'help' to list commands.\nadaptiveos> ");
	for (;;) {
		if (!serial_read_nonblocking(&ch)) {
			task_wait_for_timer();
			continue;
		}
		if (escape_state == 1) {
			escape_state = ch == '[' ? 2 : 0;
			continue;
		}
		if (escape_state == 2) {
			escape_state = 0;
			if (ch == 'A')
				navigate_history(-1, &length, &history_position, &overflowed);
			else if (ch == 'B')
				navigate_history(1, &length, &history_position, &overflowed);
			continue;
		}
		if ((u8)ch == 0x1B) {
			escape_state = 1;
			continue;
		}
		if (ch == '\n' && previous_was_cr) {
			previous_was_cr = 0;
			continue;
		}
		previous_was_cr = ch == '\r';
		if (ch == '\r' || ch == '\n') {
			submit_line(length, overflowed);
			length = 0;
			overflowed = 0;
			history_position = 0;
		} else if (ch == '\b' || (u8)ch == 0x7F) {
			if (length > 0 && !overflowed) {
				length--;
				console_write("\b \b");
			}
		} else if ((u8)ch >= 0x20 && (u8)ch < 0x7F) {
			if (length + 1 < INPUT_CAPACITY && !overflowed) {
				input[length++] = ch;
				console_putc(ch);
			} else {
				overflowed = 1;
			}
		}
	}
}
