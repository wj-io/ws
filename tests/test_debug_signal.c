#define _POSIX_C_SOURCE 200809L
#include "diagnostics/debug_signal.h"
#include <assert.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    struct sigaction original1, original2, action = {0}, current;
    assert(!sigaction(SIGUSR1, NULL, &original1));
    assert(!sigaction(SIGUSR2, NULL, &original2));
    sigemptyset(&action.sa_mask); action.sa_handler = SIG_DFL;
    assert(!sigaction(SIGUSR1, &action, NULL));
    sigset_t selected, previous, mask;
    sigemptyset(&selected); sigaddset(&selected, SIGUSR1);
    assert(!pthread_sigmask(SIG_BLOCK, &selected, &previous));
    char error[128];
    WsDebugSignal *owner = ws_debug_signal_create(0, error, sizeof error);
    assert(owner);
    assert(!pthread_sigmask(SIG_BLOCK, NULL, &mask));
    assert(!sigismember(&mask, SIGUSR1));
    assert(!ws_debug_signal_take(owner));
    assert(!raise(SIGUSR1));
    assert(ws_debug_signal_take(owner));
    assert(!ws_debug_signal_take(owner));
    for (int i=0;i<50;i++) assert(!raise(SIGUSR1));
    assert(ws_debug_signal_take(owner));
    assert(!ws_debug_signal_take(owner));
    assert(!ws_debug_signal_create(SIGUSR2,error,sizeof error));
    assert(!strcmp(error,"DEBUG_SIGNAL_BUSY"));
    ws_debug_signal_destroy(owner);
    assert(!sigaction(SIGUSR1,NULL,&current)&&current.sa_handler==SIG_DFL);
    assert(!pthread_sigmask(SIG_BLOCK,NULL,&mask)&&sigismember(&mask,SIGUSR1));
    assert(!pthread_sigmask(SIG_SETMASK,&previous,NULL));
    action.sa_handler=SIG_IGN;assert(!sigaction(SIGUSR2,&action,NULL));
    assert(!ws_debug_signal_create(SIGUSR2,error,sizeof error));
    assert(!strcmp(error,"DEBUG_SIGNAL_IN_USE"));
    assert(!sigaction(SIGUSR2,NULL,&current)&&current.sa_handler==SIG_IGN);
    assert(!ws_debug_signal_create(SIGTERM,error,sizeof error));
    assert(!strcmp(error,"DEBUG_SIGNAL_INVALID"));
    action.sa_handler=SIG_DFL;assert(!sigaction(SIGUSR2,&action,NULL));
    owner=ws_debug_signal_create(SIGUSR2,error,sizeof error);assert(owner);
    assert(!raise(SIGUSR2)&&ws_debug_signal_take(owner));
    /* Do not overwrite an explicit host change made after registration. */
    action.sa_handler=SIG_IGN;assert(!sigaction(SIGUSR2,&action,NULL));
    ws_debug_signal_destroy(owner);
    assert(!sigaction(SIGUSR2,NULL,&current)&&current.sa_handler==SIG_IGN);
    ws_debug_signal_destroy(NULL);assert(!ws_debug_signal_take(NULL));
    assert(!sigaction(SIGUSR1,&original1,NULL));assert(!sigaction(SIGUSR2,&original2,NULL));
    puts("debug signal: coalescing, masks, restoration, ownership and host dispositions passed");
}
