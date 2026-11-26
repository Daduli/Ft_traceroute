#include "../ft_traceroute.h"

extern int final_ttl;

void ft_init_results(t_hop_result *results)
{
    for (int i = 0; i < 30; i++)
    {
        results[i].ttl = i + 1;
        results[i].rtt = INT32_MIN;
        results[i].replies = 0;
        results[i].printable = false;
    }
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
                if (i == 0 || strcmp(results[probe_to_print->ttl].res[i].ip, results[probe_to_print->ttl].res[i - 1].ip))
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
    probe_to_print->probe_nb = results[probe_to_print->ttl].replies;
}

void ft_record_result(t_hop_result *results, t_probe *probe, struct sockaddr_in *addr_in, float rtt, bool replied, t_actual_probe *probe_to_print)
{
    if (replied)
    {
        if (results[probe->ttl - 1].rtt == INT32_MIN)
            results[probe->ttl - 1].rtt = rtt;
        results[probe->ttl - 1].res[probe->probe_nb].rtt = rtt;
        results[probe->ttl - 1].res[probe->probe_nb].addr_in = *addr_in;
        inet_ntop(AF_INET, &(results[probe->ttl - 1].res[probe->probe_nb].addr_in.sin_addr), results[probe->ttl - 1].res[probe->probe_nb].ip, sizeof(results[probe->ttl - 1].res[probe->probe_nb].ip));
    }
    results[probe->ttl - 1].res[probe->probe_nb].replied = replied;
    results[probe->ttl - 1].replies++;

    if (results[probe->ttl - 1].replies == 3)
    {
        results[probe->ttl - 1].printable = true;
        ft_print_result(results, probe_to_print);
    }

    // if (results[probe_to_print->ttl].printable)
}