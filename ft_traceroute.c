#include "ft_traceroute.h"

volatile int g_max_ttl = MAX_TTL;

int main(int ac, char **av)
{
    char *hostname;
    char dst_ip[INET_ADDRSTRLEN];
    t_packet send_packet;
    struct pollfd receive_packet[1];
    t_probe *probes; // Array of probes to be sent simultaneously
    t_cursor cursor; // Next probe to send
    int num_events;
    float timeout;
    t_hop_result results[30];
    t_flags flags = {.dns_resolution = true, .max_wait = 5000.0f, .port = 33434, .probe_count = 16};
    t_actual_probe next_to_print = {.ttl = 0, .probe_nb = 0}; // Next probe to print

    // Program needs to be run as root to receive raw packets
    if (getuid())
    {
        printf("Root permission needed\n");
        return (1);
    }

    ft_parser(ac, av, &hostname, &flags);

    // Create the sending and receiving sockets
    ft_create_send_socket(&send_packet, hostname, flags.port);
    ft_create_receive_socket(&receive_packet[0]);

    // Save the IP address of the host
    inet_ntop(AF_INET, &send_packet.addr_in->sin_addr, dst_ip, sizeof(dst_ip));

    printf("traceroute to %s (%s), %d hops max, 60 byte packets\n", hostname, dst_ip, MAX_TTL);

    probes = init_probe(&cursor, flags.probe_count);
    ft_init_results(results);

    while (next_to_print.ttl < g_max_ttl)
    {
        if (cursor.ttl < g_max_ttl + 1)
            ft_send_packet(&send_packet, probes, &cursor, flags);
        timeout = compute_timeout(results, probes, &next_to_print, flags);
        num_events = poll(receive_packet, 1, (int)timeout);
        if (num_events)
            ft_receive_packet(&receive_packet[0], probes, results, &next_to_print, flags);
        else
            ft_expired_packet(&next_to_print, probes, flags.probe_count, results, flags.dns_resolution);
    }
}