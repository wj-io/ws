/* Lua-only host adapter. The opaque native implementation lives in the
 * dynamically loaded wsio provider; no pool/block/segment layout is used here. */
#include "bytebuf.h"
#include "lauxlib.h"
#include <assert.h>
#include <stdbool.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "lua_api.inc"
