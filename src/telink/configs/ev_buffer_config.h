#ifndef EV_BUFFER_CONFIG_H
#define EV_BUFFER_CONFIG_H

/*
 * Forced into the SDK's ev_buffer.c (see sdk.mk): the SDK defines these sizes
 * without #ifndef, so they cannot be overridden from the command line.
 */
#include "tl_common.h"

#if ZB_ROUTER_ROLE
/*
 * For every broadcast it relays, the stack allocates 2 bytes per neighbour. With
 * 48 neighbours that no longer fits the 60-byte buffers and moves to the
 * 152-byte ones, so provide more of them (SDK default: 8). The buffer is held
 * while the broadcast is being repeated (up to about 1.5 s), so there have to be
 * enough for a burst that fills the broadcast table (NWK_BRC_TRANSTBL_NUM).
 */
#undef BUFFER_NUM_IN_GROUP2
#define BUFFER_NUM_IN_GROUP2    28
#endif

#endif /* EV_BUFFER_CONFIG_H */
