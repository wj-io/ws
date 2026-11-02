#ifndef WS_GENERATION_H
#define WS_GENERATION_H

/* Arguments exclude `ws gen`. 0 success, 1 source/tool failure, 2 invocation,
 * infrastructure or resource failure; interrupted runs return 128 + signal.
 * Tool programs execute only in isolated child processes, never business VMs. */
int ws_generation_main(int argc, char **argv);

#endif
