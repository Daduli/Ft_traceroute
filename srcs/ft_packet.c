#include "../ft_traceroute.h"

extern int g_max_ttl;

/*
 * Move the cursor to the next probe to be sent in the queries list
 */
void ft_advance_cursor(t_cursor *probe_to_send)
{
    probe_to_send->probe_nb++;
    probe_to_send->port++;
    if (probe_to_send->probe_nb == PROBE_PER_HOP)
    {
        probe_to_send->probe_nb = 0;
        probe_to_send->ttl++;
    }
}

/*
 * Sends a packet with a specified TTL and port value to the target host
 */
void ft_send_probe(t_packet *send_packet, t_probe *probe, t_cursor *cursor, uint16_t base_port)
{
    char message[PACKET_SIZE];
    int port = base_port + cursor->port;

    memset(message, '0', PACKET_SIZE);

    if (setsockopt(send_packet->sockfd, IPPROTO_IP, IP_TTL, &cursor->ttl, sizeof(cursor->ttl)) == -1)
    {
        printf("ft_traceroute: send setsockopt failed\n");
        close(send_packet->sockfd);
        exit(1);
    }
    send_packet->addr_in->sin_port = htons(port);

    if (sendto(send_packet->sockfd, message, sizeof(message), 0, (struct sockaddr *)send_packet->addr_in, send_packet->addr_in_len) == -1)
    {
        printf("ft_traceroute: sendto failed: %s\n", strerror(errno));
        close(send_packet->sockfd);
        exit(1);
    }

    clock_gettime(CLOCK_REALTIME, &probe->send_time);
    probe->in_use = true;
    probe->ttl = cursor->ttl;
    probe->probe_nb = cursor->probe_nb;
    probe->port = port;
}

/*
 * Sends QUERIES probes simultaneously
 */
void ft_send_packet(t_packet *send_packet, t_probe *probes, t_cursor *cursor, t_flags flags)
{
    for (int i = 0; i < flags.probe_count; i++)
    {
        if (!probes[i].in_use)
        {
            ft_send_probe(send_packet, &probes[i], cursor, flags.port);
            ft_advance_cursor(cursor);
        }
    }
}

/*
 * Parse the packet outer IP and ICMP header then the inner IP and ICMP header if the ICMP type is TIME_EXCEEDED or ICMP_UNREACH
 * And  set the argument *port* from the port in the UDP header
 *
 * Returns 1 on success and 0 if the packet doesn't correspond to the mentinoned types
 */
int ft_parse_packet(char *buffer, uint16_t *port)
{
    struct ip *outer_ip = (struct ip *)buffer;
    int outer_ip_len = outer_ip->ip_hl * 4;

    struct icmp *outer_icmp = (struct icmp *)(buffer + outer_ip_len);

    if (outer_icmp->icmp_type == ICMP_TIME_EXCEEDED || outer_icmp->icmp_type == ICMP_UNREACH)
    {
        struct ip *orig_ip = (struct ip *)(buffer + outer_ip_len + 8); // 8 for ICMP header size (might change with #define)
        int orig_ip_len = orig_ip->ip_hl * 4;
        struct udphdr *orig_udp = (struct udphdr *)((char *)orig_ip + orig_ip_len); // UDP header follows IP header

        *port = ntohs(orig_udp->uh_dport);
        return (outer_icmp->icmp_type);
    }
    return (0);
}

/*
 * Scan through the probes table to find if there is one that matches the port given
 *
 * Returns the index of the probes that matched, else return -1
 */
int ft_find_probe(t_probe *probes, uint16_t port, int probe_count)
{
    int i = -1;

    while (++i < probe_count)
        if (probes[i].in_use && probes[i].port == port)
            return (i);
    return (-1);
}

void ft_receive_packet(struct pollfd *receive_packet, t_probe *probes, t_hop_result *results, t_actual_probe *next_to_print, t_flags flags)
{
    size_t size = sizeof(struct icmphdr) + sizeof(struct udphdr) + sizeof(struct iphdr) * 2;
    char buffer[size];
    struct sockaddr addr = {0};
    struct iovec iov = {.iov_base = buffer, .iov_len = sizeof(buffer)};
    char ctrl[256];
    struct msghdr msg = {.msg_name = &addr, .msg_namelen = sizeof(addr), .msg_iov = &iov, .msg_iovlen = 1, .msg_control = ctrl, .msg_controllen = sizeof(ctrl)};
    uint16_t port;
    int probe_index;
    struct timespec end_time = {0};
    int icmp_resp;
    int on = 1;

    // Set the timestamp for receiving packets via the kernel
    setsockopt(receive_packet->fd, SOL_SOCKET, SO_TIMESTAMPNS, &on, sizeof(on));

    recvmsg(receive_packet->fd, &msg, 0);

    for (struct cmsghdr *c = CMSG_FIRSTHDR(&msg); c; c = CMSG_NXTHDR(&msg, c))
        if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_TIMESTAMPNS)
            memcpy(&end_time, CMSG_DATA(c), sizeof(end_time));

    if (!(icmp_resp = ft_parse_packet(buffer, &port)))
        return;

    // Find in the probe table the one that have the same port
    probe_index = ft_find_probe(probes, port, flags.probe_count);
    // If not found, means that it's a packet we've already treated - return
    if (probe_index == -1)
        return;

    // Stops if ICMP type = UNREACH
    if (icmp_resp == ICMP_UNREACH && g_max_ttl > probes[probe_index].ttl)
        g_max_ttl = probes[probe_index].ttl;

    // Compute RTT, and save it in struct to print later
    end_time.tv_sec -= probes[probe_index].send_time.tv_sec;
    end_time.tv_nsec -= probes[probe_index].send_time.tv_nsec;
    float time_ms = (float)end_time.tv_sec * 1000 + (float)end_time.tv_nsec / 1000000;

    // Record results for printing
    ft_record_result(results, &probes[probe_index], (struct sockaddr_in *)&addr, time_ms, true, next_to_print, flags.dns_resolution);

    // Set the probe.in_use to false
    probes[probe_index].in_use = false;
}

void ft_expired_packet(t_actual_probe *next_to_print, t_probe *probes, int probe_count, t_hop_result *results, bool dns_resolution)
{
    for (int i = 0; i < probe_count; i++)
    {
        if (probes[i].ttl == next_to_print->ttl + 1 && probes[i].probe_nb == next_to_print->probe_nb)
        {
            ft_record_result(results, &probes[i], NULL, 0.0f, false, next_to_print, dns_resolution);
            probes[i].in_use = false;
            break;
        }
    }
}