/* A host's port, opened in the home router while the match runs (UPnP: most routers can, unless it is switched off).
 * Without it the router only lets in the players it was told to expect, which some routers on their side make impossible.
 * Everything runs on a thread of its own; the calls never wait, except upnp_close when asked to. */
#ifndef PORT_UPNP_H
#define PORT_UPNP_H
void upnp_open(int port, const char* home);  /* UDP port of this PC, and its address in the home network, "a.b.c.d[:port]" */
void upnp_close(int wait_ms);                /* closes it again; waits that long at most */
int upnp_looking(void);                      /* still asking the router (a few seconds) */
int upnp_address(char* out, int size);       /* 1: open, and "a.b.c.d:port" is the router's side of it */
#endif
