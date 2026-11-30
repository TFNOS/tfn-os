#pragma once

// LAN: the arcade boards on the same WiFi network find each other with UDP (main/lan.h has the OS part). An app reads
// the list of the boards on the LAN (TALKIE checks that its friend is on the LAN).

#include <stdbool.h>
#include <stdint.h>

#define LAN_PEERS 16  // (with 10 boards and the manager, 8 places are not enough)

typedef struct {
    uint8_t mac[6];
    uint32_t ip;    // network byte order: the LAN address if fresh, else the tunnel address
    bool vpn;       // ip is the tunnel address
    char name[16];  // its FRIENDS name
    char app[12];   // the app that is open on it
    int64_t seen;   // ms
} lan_peer_t;

// The boards on the LAN now (not this one). Returns how many.
int lan_peers(lan_peer_t *out, int max);
