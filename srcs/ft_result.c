#include "../ft_traceroute.h"

extern int final_ttl;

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

void ft_skip_resolved(t_hop_result *results, t_actual_probe *probe_to_print)
{
    if (probe_to_print->ttl >= final_ttl)
        return;
    while (probe_to_print->probe_nb < PROBE_PER_HOP && results[probe_to_print->ttl].res[probe_to_print->probe_nb].recorded)
        probe_to_print->probe_nb++;
}

void ft_print_result(t_hop_result *results, t_actual_probe *probe_to_print)
{
    while (probe_to_print->ttl < final_ttl && results[probe_to_print->ttl].printable)
    {
        printf(" %d  ", probe_to_print->ttl + 1);
        for (int i = 0; i < PROBE_PER_HOP; i++)
        {
            if (results[probe_to_print->ttl].res[i].replied)
            {
                inet_ntop(AF_INET, &(results[probe_to_print->ttl].res[i].addr_in.sin_addr), results[probe_to_print->ttl].res[i].ip, sizeof(results[probe_to_print->ttl].res[i].ip));

                // Change this condition as right now, it only prints the first probe's address
                if (i == 0)
                {
                    struct hostent *host = gethostbyaddr((char *)&(results[probe_to_print->ttl].res[i].addr_in).sin_addr, sizeof(struct in_addr), AF_INET);
                    printf(" %s (%s)  ", host ? host->h_name : results[probe_to_print->ttl].res[i].ip, results[probe_to_print->ttl].res[i].ip);
                }

                printf("%.3f ms  ", results[probe_to_print->ttl].res[i].rtt);

                // Get the sender's hostname
                // getnameinfo((struct sockaddr *)addr_in, addr_len, sender_hostname, 256, NULL, 0, 0);
                // printf("Hostname : %s\n", sender_hostname);
            }
            else
                printf("* ");
        }
        printf("\n");
        probe_to_print->ttl++;
    }
    probe_to_print->probe_nb = 0;
}

void ft_record_result(t_hop_result *results, t_probe *probe, struct sockaddr_in *addr_in, float rtt, bool replied, t_actual_probe *probe_to_print)
{
    if (replied)
    {
        if (results[probe->ttl - 1].rtt == INT32_MIN)
            results[probe->ttl - 1].rtt = rtt;
        results[probe->ttl - 1].res[probe->probe_nb].rtt = rtt;
        results[probe->ttl - 1].res[probe->probe_nb].addr_in = *addr_in;
    }
    results[probe->ttl - 1].res[probe->probe_nb].replied = replied;
    results[probe->ttl - 1].res[probe->probe_nb].recorded = true;
    results[probe->ttl - 1].replies++;

    if (results[probe->ttl - 1].replies == 3)
    {
        results[probe->ttl - 1].printable = true;
        ft_print_result(results, probe_to_print);
    }

    ft_skip_resolved(results, probe_to_print);

    // if (results[probe_to_print->ttl].printable)
}