#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#include "fault.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static unsigned char alternate_stack[128 * 1024];
static struct sigaction default_action;
static int installed;

static void literal(char *buffer, size_t *used, const char *text) {
    while (*text && *used < 380) buffer[(*used)++] = *text++;
}

static void unsigned_number(char *buffer, size_t *used, uintptr_t value, unsigned base) {
    static const char digits[] = "0123456789abcdef";
    char reverse[2 * sizeof(uintptr_t) + 24];
    size_t count = 0;
    do { reverse[count++] = digits[value % base]; value /= base; } while (value && count < sizeof reverse);
    while (count && *used < 380) buffer[(*used)++] = reverse[--count];
}

static const char *signal_name(int number) {
    switch (number) {
    case SIGSEGV: return "SIGSEGV";
    case SIGABRT: return "SIGABRT";
    case SIGBUS: return "SIGBUS";
    case SIGILL: return "SIGILL";
    case SIGFPE: return "SIGFPE";
    default: return "UNKNOWN";
    }
}

static void fatal_signal(int number, siginfo_t *information, void *context) {
    (void)context;
    char message[384]; size_t length = 0;
    literal(message, &length, "WS_FATAL signal="); literal(message, &length, signal_name(number));
    literal(message, &length, " pid="); unsigned_number(message, &length, (uintptr_t)getpid(), 10);
    if (information && information->si_code > 0 && number != SIGABRT) {
        literal(message, &length, " address=0x");
        unsigned_number(message, &length, (uintptr_t)information->si_addr, 16);
    }
    literal(message, &length, " action=terminate external_restart_required\n");
    /* Only on this terminal path: nonblocking stderr avoids waiting forever
     * for a full pipe. Never change normal logging's descriptor flags. */
    int flags = fcntl(STDERR_FILENO, F_GETFL);
    if (flags >= 0 && fcntl(STDERR_FILENO, F_SETFL, flags | O_NONBLOCK) == 0)
        (void)write(STDERR_FILENO, message, length);
    (void)sigaction(number, &default_action, NULL);
    sigset_t signal;
    sigemptyset(&signal); sigaddset(&signal, number);
    (void)sigprocmask(SIG_UNBLOCK, &signal, NULL);
    (void)kill(getpid(), number);
    _exit(128 + number);
}

int ws_fault_install(char *error, size_t capacity) {
    if (installed) return 1;
    memset(&default_action, 0, sizeof default_action);
    default_action.sa_handler = SIG_DFL;
    sigemptyset(&default_action.sa_mask);
    stack_t previous;
    if (sigaltstack(NULL, &previous)) goto failed;
    if (previous.ss_flags & SS_DISABLE) {
        stack_t stack = {.ss_sp=alternate_stack, .ss_size=sizeof alternate_stack, .ss_flags=0};
        if (sigaltstack(&stack, NULL)) goto failed;
    }
    const int signals[] = {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE};
    for (size_t i = 0; i < sizeof signals / sizeof signals[0]; ++i) {
        struct sigaction current;
        if (sigaction(signals[i], NULL, &current)) goto failed;
        if (current.sa_handler != SIG_DFL) continue;
        struct sigaction action = {0};
        action.sa_sigaction = fatal_signal;
        action.sa_flags = SA_SIGINFO | SA_RESETHAND | SA_ONSTACK;
        sigemptyset(&action.sa_mask); sigaddset(&action.sa_mask, SIGPIPE);
        if (sigaction(signals[i], &action, NULL)) goto failed;
    }
    installed = 1;
    return 1;
failed:
    if (capacity) snprintf(error, capacity, "FAULT_HANDLER_SETUP: %s", strerror(errno));
    return 0;
}

void ws_fault_write(const char *message, size_t length) {
    if (!message) return;
    if (length > 16384) length = 16384;
    sigset_t mask, previous, pending;
    sigemptyset(&mask); sigaddset(&mask, SIGPIPE);
    int saved = errno;
    if (pthread_sigmask(SIG_BLOCK, &mask, &previous)) return;
    bool was_pending = sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE);
    bool broken = false;
    for (size_t used = 0; used < length;) {
        ssize_t count = write(STDERR_FILENO, message + used, length - used);
        if (count > 0) used += (size_t)count;
        else if (count < 0 && errno == EINTR) continue;
        else { broken = errno == EPIPE; break; }
    }
    if (broken && !was_pending && !sigismember(&previous, SIGPIPE)) {
        if (sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE)) {
            int number, code;
            do { code = sigwait(&mask, &number); } while (code == EINTR);
        }
    }
    (void)pthread_sigmask(SIG_SETMASK, &previous, NULL);
    errno = saved;
}

int ws_fault_lua_panic(lua_State *L) {
    const char *message = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string Lua panic";
    ws_fault_write("WS_LUA_PANIC: ", sizeof "WS_LUA_PANIC: " - 1);
    ws_fault_write(message, strlen(message)); ws_fault_write("\n", 1);
    abort();
}

void ws_fault_lua_error(lua_State *L, char *output, size_t capacity) {
    if (!capacity) return;
    const char *message = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "non-string Lua error";
    int count = snprintf(output, capacity, "%s", message);
    size_t used = count < 0 ? 0 : (size_t)count < capacity ? (size_t)count : capacity - 1;
    lua_Debug frame;
    for (int level = 0; level < 24 && used + 64 < capacity && lua_getstack(L, level, &frame); ++level) {
        if (!lua_getinfo(L, "nSl", &frame)) break;
        count = snprintf(output + used, capacity - used, "\n  at %s:%d in %s",
                         frame.short_src, frame.currentline, frame.name ? frame.name : frame.what);
        if (count < 0) break;
        used += (size_t)count < capacity - used ? (size_t)count : capacity - used - 1;
    }
}
