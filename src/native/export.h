#ifndef WS_NATIVE_EXPORT_COMMAND_H
#define WS_NATIVE_EXPORT_COMMAND_H

/* Explicit trusted metadata loading. Arguments exclude ws/native. Returns0
 * success,1 metadata/render/output failure,2 command-line argument failure.
 * This command never creates/initializes a module instance. dlopen constructors
 * and the descriptor entry are plugin code and do execute during metadata load. */
int ws_native_main(int argc, char **argv);

#endif
