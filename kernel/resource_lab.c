#include "kernel.h"

#define RESOURCE_MAX_PROCESSES 5
#define RESOURCE_MAX_TYPES 5
#define RESOURCE_MAX_INSTANCES 16
#define RESOURCE_GRAPH_NODES (RESOURCE_MAX_PROCESSES + RESOURCE_MAX_TYPES)

struct resource_scenario {
	u32 process_count;
	u32 resource_count;
	u32 total[RESOURCE_MAX_TYPES];
	u32 allocation[RESOURCE_MAX_PROCESSES][RESOURCE_MAX_TYPES];
	u32 maximum[RESOURCE_MAX_PROCESSES][RESOURCE_MAX_TYPES];
};

static struct resource_scenario scenario;

void resource_lab_init(void)
{
	u32 p, r;
	scenario.process_count = 0;
	scenario.resource_count = 0;
	for (r = 0; r < RESOURCE_MAX_TYPES; r++)
		scenario.total[r] = 0;
	for (p = 0; p < RESOURCE_MAX_PROCESSES; p++) {
		for (r = 0; r < RESOURCE_MAX_TYPES; r++) {
			scenario.allocation[p][r] = 0;
			scenario.maximum[p][r] = 0;
		}
	}
}

int resource_lab_configure(u32 processes, u32 resource_types)
{
	u32 p, r;
	if (processes == 0 || processes > RESOURCE_MAX_PROCESSES ||
	    resource_types == 0 || resource_types > RESOURCE_MAX_TYPES)
		return 0;
	resource_lab_init();
	scenario.process_count = processes;
	scenario.resource_count = resource_types;
	for (r = 0; r < resource_types; r++)
		scenario.total[r] = 1;
	for (p = 0; p < processes; p++) {
		for (r = 0; r < resource_types; r++)
			scenario.maximum[p][r] = 1;
	}
	return 1;
}

int resource_lab_set_total(u32 resource, u32 instances)
{
	u32 p, allocated = 0;
	if (resource >= scenario.resource_count || instances == 0 ||
	    instances > RESOURCE_MAX_INSTANCES)
		return 0;
	for (p = 0; p < scenario.process_count; p++) {
		allocated += scenario.allocation[p][resource];
		if (scenario.maximum[p][resource] > instances)
			return 0;
	}
	if (allocated > instances)
		return 0;
	scenario.total[resource] = instances;
	return 1;
}

int resource_lab_set_maximum(u32 process, u32 resource, u32 units)
{
	if (process >= scenario.process_count || resource >= scenario.resource_count ||
	    units > scenario.total[resource] ||
	    units < scenario.allocation[process][resource])
		return 0;
	scenario.maximum[process][resource] = units;
	return 1;
}

int resource_lab_set_allocation(u32 process, u32 resource, u32 units)
{
	u32 p, other_allocated = 0;
	if (process >= scenario.process_count || resource >= scenario.resource_count ||
	    units > scenario.maximum[process][resource])
		return 0;
	for (p = 0; p < scenario.process_count; p++) {
		if (p != process)
			other_allocated += scenario.allocation[p][resource];
	}
	if (other_allocated + units > scenario.total[resource])
		return 0;
	scenario.allocation[process][resource] = units;
	return 1;
}

static u32 allocated_total(u32 resource)
{
	u32 p, sum = 0;
	for (p = 0; p < scenario.process_count; p++)
		sum += scenario.allocation[p][resource];
	return sum;
}

void resource_lab_show(void)
{
	u32 p, r;
	if (scenario.process_count == 0) {
		console_write("Resource scenario is not initialized. Use resinit <processes> <types>.\n");
		return;
	}
	console_write("Resources: ");
	console_write_dec(scenario.resource_count);
	console_write(" types; processes: ");
	console_write_dec(scenario.process_count);
	console_write("\nTotal:     ");
	for (r = 0; r < scenario.resource_count; r++) {
		console_write("R"); console_write_dec(r); console_write("=");
		console_write_dec(scenario.total[r]); console_write(r + 1 == scenario.resource_count ? "\n" : "  ");
	}
	console_write("Available: ");
	for (r = 0; r < scenario.resource_count; r++) {
		console_write("R"); console_write_dec(r); console_write("=");
		console_write_dec(scenario.total[r] - allocated_total(r));
		console_write(r + 1 == scenario.resource_count ? "\n" : "  ");
	}
	for (p = 0; p < scenario.process_count; p++) {
		console_write("P"); console_write_dec(p); console_write(" alloc[");
		for (r = 0; r < scenario.resource_count; r++) {
			console_write_dec(scenario.allocation[p][r]);
			console_write(r + 1 == scenario.resource_count ? "] max[" : " ");
		}
		for (r = 0; r < scenario.resource_count; r++) {
			console_write_dec(scenario.maximum[p][r]);
			console_write(r + 1 == scenario.resource_count ? "]\n" : " ");
		}
	}
}

static int graph_visit(u32 node, u32 nodes,
		       u8 graph[RESOURCE_GRAPH_NODES][RESOURCE_GRAPH_NODES],
		       u8 color[RESOURCE_GRAPH_NODES])
{
	u32 next;
	color[node] = 1;
	for (next = 0; next < nodes; next++) {
		if (!graph[node][next])
			continue;
		if (color[next] == 1)
			return 1;
		if (color[next] == 0 && graph_visit(next, nodes, graph, color))
			return 1;
	}
	color[node] = 2;
	return 0;
}

int resource_lab_check_graph(void)
{
	u8 graph[RESOURCE_GRAPH_NODES][RESOURCE_GRAPH_NODES] = {{0}};
	u8 color[RESOURCE_GRAPH_NODES] = {0};
	u32 p, r, node, nodes;
	if (scenario.process_count == 0)
		return 0;
	for (r = 0; r < scenario.resource_count; r++) {
		if (scenario.total[r] != 1) {
			console_write("RAG check requires exactly one instance of every resource type.\n");
			return 1;
		}
	}
	nodes = scenario.process_count + scenario.resource_count;
	for (p = 0; p < scenario.process_count; p++) {
		for (r = 0; r < scenario.resource_count; r++) {
			u32 resource_node = scenario.process_count + r;
			if (scenario.allocation[p][r] > 1 || scenario.maximum[p][r] > 1) {
				console_write("RAG check requires allocation and claims of 0 or 1.\n");
				return 1;
			}
			if (scenario.allocation[p][r] == 1)
				graph[resource_node][p] = 1; /* assignment edge */
			if (scenario.maximum[p][r] > scenario.allocation[p][r])
				graph[p][resource_node] = 1; /* remaining claim edge */
		}
	}
	for (node = 0; node < nodes; node++) {
		if (color[node] == 0 && graph_visit(node, nodes, graph, color)) {
			console_write("RAG safety check: UNSAFE state (cycle in claim/allocation graph).\n");
			return 1;
		}
	}
	console_write("RAG safety check: SAFE state (no cycle in claim/allocation graph).\n");
	return 1;
}

static int can_finish(u32 process, const u32 work[RESOURCE_MAX_TYPES])
{
	u32 r;
	for (r = 0; r < scenario.resource_count; r++) {
		if (scenario.maximum[process][r] - scenario.allocation[process][r] > work[r])
			return 0;
	}
	return 1;
}

int resource_lab_check_banker(void)
{
	u32 work[RESOURCE_MAX_TYPES] = {0};
	u8 finish[RESOURCE_MAX_PROCESSES] = {0};
	u32 sequence[RESOURCE_MAX_PROCESSES];
	u32 sequence_count = 0;
	u32 p, r, pass;
	int progress;
	if (scenario.process_count == 0)
		return 0;
	for (r = 0; r < scenario.resource_count; r++) {
		u32 used = allocated_total(r);
		if (used > scenario.total[r]) {
			console_write("Invalid scenario: allocation exceeds total instances.\n");
			return 0;
		}
		work[r] = scenario.total[r] - used;
	}
	for (p = 0; p < scenario.process_count; p++) {
		for (r = 0; r < scenario.resource_count; r++) {
			if (scenario.allocation[p][r] > scenario.maximum[p][r]) {
				console_write("Invalid scenario: allocation exceeds declared maximum.\n");
				return 0;
			}
		}
	}
	for (pass = 0; pass < scenario.process_count; pass++) {
		progress = 0;
		for (p = 0; p < scenario.process_count; p++) {
			if (finish[p] || !can_finish(p, work))
				continue;
			for (r = 0; r < scenario.resource_count; r++)
				work[r] += scenario.allocation[p][r];
			finish[p] = 1;
			sequence[sequence_count++] = p;
			progress = 1;
		}
		if (!progress)
			break;
	}
	for (p = 0; p < scenario.process_count; p++) {
		if (!finish[p]) {
			console_write("Banker safety check: UNSAFE state; unfinished processes: ");
			for (p = 0; p < scenario.process_count; p++) {
				if (!finish[p]) {
					console_write("P"); console_write_dec(p); console_write(" ");
				}
			}
			console_write("\n");
			return 1;
		}
	}
	console_write("Banker safety check: SAFE state; safe sequence: ");
	for (p = 0; p < sequence_count; p++) {
		console_write("P"); console_write_dec(sequence[p]);
		console_write(p + 1 == sequence_count ? "\n" : " -> ");
	}
	return 1;
}
