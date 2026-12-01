#include "../ft_traceroute.h"

extern int g_max_ttl;

void ft_init_results(t_hop_result *results)
{
    memset(results, 0, sizeof(t_hop_result) * MAX_TTL);
    for (int i = 0; i < 30; i++)
    {
        results[i].ttl = i + 1;
        results[i].rtt = INT32_MIN;
        results[i].replies = 0;
        results[i].printable = false;
    }
}

void ft_skip_resolved(t_hop_result *results, t_actual_probe *next_to_print)
{
    if (next_to_print->ttl >= g_max_ttl)
        return;
    while (next_to_print->probe_nb < PROBE_PER_HOP && results[next_to_print->ttl].res[next_to_print->probe_nb].recorded)
        next_to_print->probe_nb++;
}

void ft_print_result(t_hop_result *results, t_actual_probe *next_to_print, bool dns_resolution)
{
    while (next_to_print->ttl < g_max_ttl && results[next_to_print->ttl].printable)
    {
        char last_ip[INET_ADDRSTRLEN] = "";

        printf(" %d  ", next_to_print->ttl + 1);

        for (int i = 0; i < PROBE_PER_HOP; i++)
        {
            t_probe_result *hop = &results[next_to_print->ttl].res[i];

            if (hop->replied)
            {
                inet_ntop(AF_INET, &(hop->addr_in.sin_addr), hop->ip, sizeof(hop->ip));

                if (dns_resolution && strcmp(hop->ip, last_ip))
                {
                    struct hostent *host = gethostbyaddr((char *)&(hop->addr_in).sin_addr, sizeof(struct in_addr), AF_INET);
                    printf(" %s (%s)  ", host ? host->h_name : hop->ip, hop->ip);
                    strcpy(last_ip, hop->ip);
                }
                else
                {
                    printf(" %s  ", hop->ip);
                    strcpy(last_ip, hop->ip);
                }

                printf("%.3f ms  ", hop->rtt);
            }
            else
                printf("* ");
        }
        printf("\n");
        next_to_print->ttl++;
    }
    next_to_print->probe_nb = 0;
}

void ft_record_result(t_hop_result *results, t_probe *probe, struct sockaddr_in *addr_in, float rtt, bool replied, t_actual_probe *next_to_print, bool dns_resolution)
{
    int hop_nb = probe->ttl - 1, probe_nb = probe->probe_nb;

    if (replied)
    {
        if (results[hop_nb].rtt == INT32_MIN)
            results[hop_nb].rtt = rtt;
        results[hop_nb].res[probe_nb].rtt = rtt;
        results[hop_nb].res[probe_nb].addr_in = *addr_in;
    }
    results[hop_nb].res[probe_nb].replied = replied;
    results[hop_nb].res[probe_nb].recorded = true;
    results[hop_nb].replies++;

    if (results[hop_nb].replies == 3)
    {
        results[hop_nb].printable = true;
        ft_print_result(results, next_to_print, dns_resolution);
    }

    ft_skip_resolved(results, next_to_print);
}