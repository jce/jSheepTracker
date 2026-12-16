#ifndef HAVE_NET_H
#define HAVE_NET_H

#include <stddef.h>

void net_init(void);
void net_deinit(void);
int net_send_batch(const char*, char*, size_t);
bool net_wifi_on(void); // Returns successfully getting an IP.
void net_wifi_off(void);
void net_time_sync(void);






#endif // HAVE_NET_H