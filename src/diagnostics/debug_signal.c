#include "debug_signal.h"
#include "fault.h"
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct WsDebugSignal {
    int number;
    struct sigaction previous;
    sigset_t previous_mask;
};
static pthread_mutex_t ownership = PTHREAD_MUTEX_INITIALIZER;
static WsDebugSignal *owner;
/* Lock-free C atomics are signal-safe and also cover delivery on restart
 * worker threads. One word binds the pending bit to its registered signal. */
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "debug signal requires lock-free int atomics");
static _Atomic unsigned notification;

static void notify(int number) {
    unsigned observed = atomic_load_explicit(&notification, memory_order_relaxed);
    if ((observed >> 1) == (unsigned)number)
        (void)atomic_compare_exchange_strong_explicit(&notification, &observed, observed | 1u,
                                                     memory_order_relaxed, memory_order_relaxed);
}

WsDebugSignal *ws_debug_signal_create(int number, char *error, size_t capacity) {
    if (!number) number = SIGUSR1;
    const char *failure = NULL;
    WsDebugSignal *result = NULL;
    pthread_mutex_lock(&ownership);
    if (number != SIGUSR1 && number != SIGUSR2) failure = "DEBUG_SIGNAL_INVALID";
    else if (owner) failure = "DEBUG_SIGNAL_BUSY";
    else {
        result = calloc(1, sizeof *result);
        if (!result) failure = "OUT_OF_MEMORY";
        else if (sigaction(number, NULL, &result->previous) != 0) failure = "DEBUG_SIGNAL_SETUP";
        else if (result->previous.sa_handler != SIG_DFL) failure = "DEBUG_SIGNAL_IN_USE";
        else {
            struct sigaction action = {0};
            action.sa_handler = notify;
            action.sa_flags = SA_RESTART;
            sigemptyset(&action.sa_mask);
            sigset_t selected;
            sigemptyset(&selected); sigaddset(&selected, number);
            atomic_store_explicit(&notification, (unsigned)number << 1, memory_order_relaxed);
            if (sigaction(number, &action, NULL) != 0) failure = "DEBUG_SIGNAL_SETUP";
            else {
                int status = pthread_sigmask(SIG_UNBLOCK, &selected, &result->previous_mask);
                if (status) {
                    (void)sigaction(number, &result->previous, NULL);
                    failure = "DEBUG_SIGNAL_SETUP";
                } else {
                    result->number = number;
                    owner = result;
                }
            }
        }
    }
    if (failure) {
        if (!owner) atomic_store_explicit(&notification, 0, memory_order_relaxed);
        free(result); result = NULL;
        if (capacity) snprintf(error, capacity, "%s", failure);
    }
    pthread_mutex_unlock(&ownership);
    return result;
}

int ws_debug_signal_take(WsDebugSignal *signal) {
    if (!signal) return 0;
    return (atomic_fetch_and_explicit(&notification, ~1u, memory_order_relaxed) & 1u) != 0;
}

void ws_debug_signal_destroy(WsDebugSignal *signal) {
    if (!signal) return;
    pthread_mutex_lock(&ownership);
    bool failed = false;
    if (owner == signal) {
        atomic_store_explicit(&notification, 0, memory_order_relaxed);
        struct sigaction current;
        if (sigaction(signal->number, NULL, &current)) failed = true;
        else if (current.sa_handler == notify) {
            if (sigaction(signal->number, &signal->previous, NULL)) failed = true;
            sigset_t selected;
            sigemptyset(&selected); sigaddset(&selected, signal->number);
            if (pthread_sigmask(sigismember(&signal->previous_mask, signal->number) ? SIG_BLOCK : SIG_UNBLOCK,
                                &selected, NULL)) failed = true;
        }
        owner = NULL;
    }
    pthread_mutex_unlock(&ownership);
    free(signal);
    if (failed) {
        static const char message[] = "[ws.debug_signal] restore_failed\n";
        ws_fault_write(message, sizeof message - 1);
    }
}
