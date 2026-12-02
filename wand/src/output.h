#ifndef OUTPUT_H
#define OUTPUT_H

#include <stdbool.h>
#include "../../common/protocol.h"

// Enable UART on P2.0 (TX) and P2.6 (RX). Call after cybsp_init().
void output_init(void);

// Send one framed packet with the next sequence number. Return false for an
// invalid wand ID or shape. BNS_SHAPE_NONE sends a heartbeat. `perfect` sets
// BNS_SHAPE_PERFECT (a boosted spell).
bool output_send(uint8_t wand_id, bns_shape_t shape, bool perfect);

// Return the next valid shape packet without blocking. Partial frames persist
// across calls. Heartbeats are skipped and *out is only written on success.
bool output_poll(bns_packet_t *out);

#endif // OUTPUT_H
