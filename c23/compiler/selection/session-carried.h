#ifndef EXACT_SELECTION_SESSION_CARRIED_H
#define EXACT_SELECTION_SESSION_CARRIED_H

#include "session-connection.h"
#include "session-state.h"

struct session_carrier;
void session_carrier_dispatch(struct session_carrier **carrier, struct session_state *state,
                              struct channel_sender *inbox);
void session_carrier_deliver(struct session_state *state, struct session_call_job *job);
void session_carrier_close(struct session_carrier *carrier);
void session_discard_message(void *raw);

#endif
