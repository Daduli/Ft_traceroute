#include "../ft_traceroute.h"

/*
 * Prints the help message
 */
void print_help()
{
    printf("Usage: ./ft_traceroute [OPTIONS...] HOST\n"
           "Tracks the route packets take to a network host.\n\n"
           "Options:\n"
           "  --help\t\tRead this help and exit\n");
    exit(0);
}

/*
 * Initialize the data for the probes to be sent
 * Returns an array of t_probe of the number of probes to be sent out simultaneously
 */
t_probe *init_probe(t_cursor *probe_to_send, size_t probe_nb)
{
    probe_to_send->ttl = START_TTL;
    probe_to_send->probe_nb = 0;
    probe_to_send->port = 0;
    return ((t_probe *)calloc(probe_nb, sizeof(t_probe)));
}

/*
 * Go through all the probes sent and find the earliest one to timeout
 * Returns the earliest timeout
 */
float compute_timeout(t_hop_result *results, t_probe *probes, t_actual_probe *probe_to_print, t_flags flags)
{
    float deadline = flags.max_wait;
    for (int i = probe_to_print->ttl; i < MAX_TTL; i++)
    {
        if (results[i].rtt != INT32_MIN)
        {
            if (i == probe_to_print->ttl)
                deadline = results[i].rtt * 3.0f;
            else
                deadline = results[i].rtt * 10.0f;
            break;
        }
    }

    if (deadline > flags.max_wait)
        deadline = flags.max_wait;

    float time_passed = 0.0f;
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);

    for (int i = 0; i < flags.probe_count; i++)
    {
        if (probes[i].in_use && probes[i].ttl == probe_to_print->ttl + 1 && probes[i].probe_nb == probe_to_print->probe_nb)
        {
            now.tv_sec -= probes[i].send_time.tv_sec;
            now.tv_nsec -= probes[i].send_time.tv_nsec;
            time_passed = (float)now.tv_sec * 1000 + (float)now.tv_nsec / 1000000;
            break;
        }
    }

    float timeout = deadline - time_passed;

    return (timeout < 0.0f ? 0.0f : timeout + 1.0f);
}