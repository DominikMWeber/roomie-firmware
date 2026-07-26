/* ###### Includes ###### */
#include "fsm.h"

/* ###### Private defines ###### */
#define TRAN(target_, id_)                                                     \
    (state = (state_handler)(target_), current_state_id = (id_),               \
     TRAN_STATE) // Updates the state variable and returns TRAN_STATE

/* ###### Private functions ###### */
static fsm_state_t fsm_state_boot(fsm_event_t const * const e);
static fsm_state_t fsm_state_fw_update(fsm_event_t const * const e);
static fsm_state_t fsm_state_init(fsm_event_t const * const e);
static fsm_state_t fsm_state_ready(fsm_event_t const * const e);
static fsm_state_t fsm_state_incoming(fsm_event_t const * const e);
static fsm_state_t fsm_state_during_call(fsm_event_t const * const e);
static fsm_state_t fsm_state_outgoing(fsm_event_t const * const e);
static fsm_state_t fsm_state_connect(fsm_event_t const * const e);
static fsm_state_t fsm_state_non_recoverable(fsm_event_t const * const e);
static fsm_state_t fsm_state_notify(fsm_event_t const * const e);

/* ###### Private variables ###### */
static state_handler state =
    &fsm_state_boot; // States are represented as functions, default state is
                     // boot state
static fsm_state_id_t current_state_id =
    FSM_STATE_BOOT; // State identifier to expose to external modules.

static const fsm_callbacks_t* fsm_cb =
    (fsm_callbacks_t*)0; // Struct for callback functions defined by other
                         // modules

static fsm_event_t const entry_event = {
    .sig = ENTRY_SIG}; // Represents an event to enter a state

static fsm_event_t const exit_event = {
    .sig = EXIT_SIG}; // Represents an event to exit a state

/* ###### Public function implementation ###### */
void fsm_init()
{
    /* Check that this function is only called after system start up. */
    if (state == &fsm_state_boot)
    {
        fsm_dispatch(&entry_event);
    }
}

void fsm_dispatch(fsm_event_t const * const e)
{
    fsm_state_t   status;
    state_handler prev_state = state;

    if (state != (state_handler)0)
    {
        status = (*state)(e); // Call state event function for current event

        /* Was transition taken? */
        if (status == TRAN_STATE)
        {
            (*prev_state)(&exit_event); // Call exit code for previous state
            (*state)(&entry_event);     // Call entry code for current state
        }
    }
}

void fsm_register_callbacks(const fsm_callbacks_t* cb) { fsm_cb = cb; }

fsm_state_id_t fsm_get_state() { return current_state_id; }

/* ###### Private functions implementation ###### */
static fsm_state_t fsm_state_boot(fsm_event_t const * const e)
{
    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_boot_entry)
        {
            fsm_cb->on_boot_entry();
        }

        return TRAN(fsm_state_fw_update,
                    FSM_STATE_FW_UPDATE); // Automatic transition to fw update
                                          // check, before init
    }
    case EXIT_SIG:
    {
        return HANDLED_STATE;
    }
    default:
    {
        return IGNORED_STATE;
    }
    }
}

static fsm_state_t fsm_state_fw_update(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_fw_update_entry)
        {
            fsm_cb->on_fw_update_entry();
        }
        status = HANDLED_STATE;
        break;
    }
    case FW_UPDATE_DONE_SIG:
    {
        if (fsm_cb && fsm_cb->on_fw_update_to_init)
        {
            fsm_cb->on_fw_update_to_init();
        }

        /*
         * on_fw_update_to_init() may dispatch an event that changes the
         * current state. If so, do not overwrite it here.
         */
        if (state != &fsm_state_fw_update)
        {
            status = HANDLED_STATE;
            break;
        }

        status = TRAN(fsm_state_init, FSM_STATE_INIT);
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}

static fsm_state_t fsm_state_init(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_init_entry)
        {
            fsm_cb->on_init_entry();
        }
        status = HANDLED_STATE;
        break;
    }
    case INIT_DONE_SIG:
    {
        if (fsm_cb && fsm_cb->on_init_to_connect)
        {
            fsm_cb->on_init_to_connect();
        }

        /*
         * on_init_to_connect() may dispatch NON_RECOVERABLE_SIG and change
         * the current state. If so, do not overwrite it here.
         */
        if (state != &fsm_state_init)
        {
            status = HANDLED_STATE;
            break;
        }

        status = TRAN(fsm_state_connect, FSM_STATE_CONNECT);
        break;
    }
    case NON_RECOVERABLE_SIG:
    {
        status = TRAN(fsm_state_non_recoverable, FSM_STATE_NON_RECOVERABLE);
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}

static fsm_state_t fsm_state_ready(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        status = HANDLED_STATE;
        break;
    }
    case EXIT_SIG:
    {
        // Nothin' to do here. Everything is setup and ready to go.
        status = HANDLED_STATE;
        break;
    }
    case PEER_REQUEST_SIG: // Peer requests a call -> incoming call
    {
        // NOTE: Relevant transitions are performed in entry function of
        // incoming state.
        status = TRAN(fsm_state_incoming, FSM_STATE_INCOMING);
        break;
    }
    case HOST_REQUEST_SIG: // Host (this device) requests a call -> outgoing
                           // call
    {
        // NOTE: Relevant transitions are performed in entry function of
        // outgoing state.
        status = TRAN(fsm_state_outgoing, FSM_STATE_OUTGOING);
        break;
    }
    case HOST_NOTIFY_SIG: // Host (this device) requests a notification ->
                          // notify
    case PEER_NOTIFY_SIG: // Peer requests a notification -> notify
    {
        status = TRAN(fsm_state_notify, FSM_STATE_NOTIFY);
        break;
    }
    case CONN_NO_CONN_SIG:
    {
        status = TRAN(fsm_state_connect, FSM_STATE_CONNECT);
        break;
    }
    case NON_RECOVERABLE_SIG:
    {
        status = TRAN(fsm_state_non_recoverable, FSM_STATE_NON_RECOVERABLE);
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}

static fsm_state_t fsm_state_incoming(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_incoming_entry)
        {
            fsm_cb->on_incoming_entry();
        }

        status = HANDLED_STATE;
        break;
    }
    case EXIT_SIG:
    {
        if (fsm_cb && fsm_cb->on_incoming_exit)
        {
            fsm_cb->on_incoming_exit();
        }

        status = HANDLED_STATE;
        break;
    }
    case HOST_ACCEPT_SIG: // Requested call from peer accepted by this device ->
                          // during call now
    {
        if (fsm_cb && fsm_cb->on_incoming_to_duringcall)
        {
            fsm_cb->on_incoming_to_duringcall();
        }

        status = TRAN(fsm_state_during_call, FSM_STATE_DURING_CALL);
        break;
    }
    case HOST_REJECT_SIG: // Requested call from peer rejected by this device
    case PEER_REJECT_SIG: // Peer rejected its own calling attempt
    {
        if (fsm_cb && fsm_cb->on_incoming_to_ready)
        {
            fsm_cb->on_incoming_to_ready(e->from_local);
        }

        status = TRAN(fsm_state_ready, FSM_STATE_READY);
        break;
    }
    case CONN_NO_CONN_SIG:
    {
        status = TRAN(fsm_state_connect, FSM_STATE_CONNECT);
        break;
    }
    case NON_RECOVERABLE_SIG:
    {
        status = TRAN(fsm_state_non_recoverable, FSM_STATE_NON_RECOVERABLE);
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}

static fsm_state_t fsm_state_during_call(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_duringcall_entry)
        {
            fsm_cb->on_duringcall_entry();
        }

        status = HANDLED_STATE;
        break;
    }
    case EXIT_SIG:
    {
        if (fsm_cb && fsm_cb->on_duringcall_exit)
        {
            fsm_cb->on_duringcall_exit();
        }

        status = HANDLED_STATE;
        break;
    }
    case HOST_REJECT_SIG: // This device closed the connection
    case PEER_REJECT_SIG: // Peer device closed the connection
    {
        if (fsm_cb && fsm_cb->on_duringcall_to_ready)
        {
            fsm_cb->on_duringcall_to_ready(e->from_local);
        }

        status = TRAN(fsm_state_ready, FSM_STATE_READY);
        break;
    }
    case CONN_NO_CONN_SIG:
    {
        status = TRAN(fsm_state_connect, FSM_STATE_CONNECT);
        break;
    }
    case NON_RECOVERABLE_SIG:
    {
        status = TRAN(fsm_state_non_recoverable, FSM_STATE_NON_RECOVERABLE);
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}

static fsm_state_t fsm_state_outgoing(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_outgoing_entry)
        {
            fsm_cb->on_outgoing_entry();
        }

        status = HANDLED_STATE;
        break;
    }
    case EXIT_SIG:
    {
        if (fsm_cb && fsm_cb->on_outgoing_exit)
        {
            fsm_cb->on_outgoing_exit();
        }

        status = HANDLED_STATE;
        break;
    }
    case HOST_REJECT_SIG: // This device rejected its own calling attempt
    case PEER_REJECT_SIG: // Call rejected by peer
    {
        if (fsm_cb && fsm_cb->on_outgoing_to_ready)
        {
            fsm_cb->on_outgoing_to_ready(e->from_local);
        }

        status = TRAN(fsm_state_ready, FSM_STATE_READY);
        break;
    }
    case PEER_ACCEPT_SIG: // Call accepted by peer -> during call now
    {
        if (fsm_cb && fsm_cb->on_outgoing_to_duringcall)
        {
            fsm_cb->on_outgoing_to_duringcall();
        }

        status = TRAN(fsm_state_during_call, FSM_STATE_DURING_CALL);
        break;
    }
    case CONN_NO_CONN_SIG:
    {
        status = TRAN(fsm_state_connect, FSM_STATE_CONNECT);
        break;
    }
    case NON_RECOVERABLE_SIG:
    {
        status = TRAN(fsm_state_non_recoverable, FSM_STATE_NON_RECOVERABLE);
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}

static fsm_state_t fsm_state_connect(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_connect_entry)
        {
            fsm_cb->on_connect_entry();
        }

        status = HANDLED_STATE;
        break;
    }
    case EXIT_SIG:
    {
        if (fsm_cb && fsm_cb->on_connect_exit)
        {
            fsm_cb->on_connect_exit();
        }

        status = HANDLED_STATE;
        break;
    }
    case CONN_ESTABLISHED_SIG: // Connection established, go to ready state.
    {
        if (fsm_cb && fsm_cb->on_connect_to_ready)
        {
            fsm_cb->on_connect_to_ready(e->from_local);
        }

        status = TRAN(fsm_state_ready, FSM_STATE_READY);
        break;
    }
    case NON_RECOVERABLE_SIG:
    {
        status = TRAN(fsm_state_non_recoverable, FSM_STATE_NON_RECOVERABLE);
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}

static fsm_state_t fsm_state_non_recoverable(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_non_recoverable_entry)
        {
            fsm_cb->on_non_recoverable_entry();
        }

        status = HANDLED_STATE;
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}

static fsm_state_t fsm_state_notify(fsm_event_t const * const e)
{
    fsm_state_t status;

    switch (e->sig)
    {
    case ENTRY_SIG:
    {
        if (fsm_cb && fsm_cb->on_notify_entry)
        {
            fsm_cb->on_notify_entry();
        }

        status = HANDLED_STATE;
        break;
    }
    case EXIT_SIG:
    {
        if (fsm_cb && fsm_cb->on_notify_exit)
        {
            fsm_cb->on_notify_exit();
        }

        status = HANDLED_STATE;
        break;
    }
    case HOST_REJECT_SIG:
    case NOTIFY_FINISHED_SIG:
    {
        status = TRAN(fsm_state_ready, FSM_STATE_READY);
        break;
    }
    case CONN_NO_CONN_SIG:
    {
        status = TRAN(fsm_state_connect, FSM_STATE_CONNECT);
        break;
    }
    case NON_RECOVERABLE_SIG:
    {
        status = TRAN(fsm_state_non_recoverable, FSM_STATE_NON_RECOVERABLE);
        break;
    }
    default:
    {
        status = IGNORED_STATE;
        break;
    }
    }

    return status;
}
