/* Managed-coroutine bridge. The reactor owns operations, never Lua stacks. */
#define NET_SOCKET_MT "ws.net.socket"
typedef struct NetSocket {
  Module *module;
  WsNetHandle handle;
  int kind;
} NetSocket;

static int net_failure(lua_State *L, const char *code) {
  lua_pushnil(L);
  lua_pushstring(L, code ? code : "NET_ERROR");
  return 2;
}

static void net_live(lua_State *L, Module *m) {
  Task *task=*(Task **)lua_getextraspace(L);
  bool cleanup=task && task->module==m && task->kind==K_SHUTDOWN && m->shutdown_pending;
  if (m->loading || m->closing || m->fatal || m->state == M_QUIESCING ||
      m->state == M_CLOSED || m->state == M_FAILED || m->rt->shutting_down) {
    if (cleanup && !m->closing && !m->fatal && !m->rt->shutting_down) return;
    luaL_error(L, "MODULE_STOPPING");
  }
}

static Module *net_module(lua_State *L, bool waiting) {
  Module *m = api_module(L);
  net_live(L, m);
  test_wait_guard(L, m);
  (void)api_task(L, m);
  if (waiting && !lua_isyieldable(L))
    luaL_error(L, "NOT_YIELDABLE: ws.net");
  return m;
}

static WsNet *net_require(lua_State *L, Module *m) {
  if (!m->rt->net) {
    char error[256];
    m->rt->net = ws_net_create(&m->rt->net_limits, error, sizeof error);
    if (!m->rt->net)
      luaL_error(L, "%s", error);
  }
  return m->rt->net;
}

static NetSocket *net_socket(lua_State *L, Module *m, int kind) {
  NetSocket *s = luaL_checkudata(L, 1, NET_SOCKET_MT);
  luaL_argcheck(L, s->module == m, 1, "NET_OWNER");
  luaL_argcheck(L, !kind || s->kind == kind, 1, "NET_SOCKET_TYPE");
  return s;
}

static NetSocket *net_push_socket(lua_State *L, Module *m, WsNetHandle h,
                                  int kind) {
  NetSocket *s = lua_newuserdatauv(L, sizeof *s, 0);
  s->module = m;
  s->handle = 0;
  s->kind = kind;
  luaL_setmetatable(L, NET_SOCKET_MT);
  s->handle = h;
  return s;
}

static unsigned net_timeout(lua_State *L, int index) {
  lua_Integer n = luaL_optinteger(L, index, 0);
  luaL_argcheck(L, n >= 0 && n <= 3600000, index,
                "timeout_ms must be 0..3600000");
  return (unsigned)n;
}

static WsNetAddress net_address(lua_State *L, int host_index, int port_index) {
  size_t length;
  luaL_checktype(L, host_index, LUA_TSTRING);
  const char *host = lua_tolstring(L, host_index, &length);
  luaL_argcheck(L, length && !memchr(host, 0, length), host_index,
                "numeric IP required");
  lua_Integer port = luaL_checkinteger(L, port_index);
  luaL_argcheck(L, port >= 0 && port <= 65535, port_index,
                "port must be 0..65535");
  WsNetAddress address;
  WsNetError error = {0};
  if (ws_net_address_parse(host, (unsigned)port, &address, &error) < 0)
    luaL_argerror(L, host_index, error.code ? error.code : "NET_ADDRESS");
  return address;
}

static void net_push_address(lua_State *L, const WsNetAddress *a) {
  if (!a) {
    lua_pushnil(L);
    return;
  }
  char host[128];
  if (ws_net_address_format(a, host, sizeof host) < 0) {
    lua_pushnil(L);
    return;
  }
  lua_createtable(L, 0, 4);
  lua_pushstring(L, host);
  lua_setfield(L, -2, "host");
  lua_pushinteger(L, a->port);
  lua_setfield(L, -2, "port");
  lua_pushstring(L, a->family == 4 ? "ipv4" : "ipv6");
  lua_setfield(L, -2, "family");
  if (a->scope_id) {
    lua_pushinteger(L, a->scope_id);
    lua_setfield(L, -2, "scope_id");
  }
}

static int net_close(lua_State *L) {
  NetSocket *s = luaL_checkudata(L, 1, NET_SOCKET_MT);
  WsNetError error = {0};
  if (s->handle && s->module->rt->net &&
      ws_net_close(s->module->rt->net, s->module->incarnation, s->handle,
                   &error) < 0)
    return net_failure(L, error.code);
  s->handle = 0;
  lua_pushboolean(L, 1);
  return 1;
}

static int net_finalize(lua_State *L) {
  NetSocket *s = luaL_testudata(L, 1, NET_SOCKET_MT);
  if (s && s->handle) {
    WsNetError error = {0};
    if (s->module->rt->net)
      (void)ws_net_close(s->module->rt->net, s->module->incarnation, s->handle,
                         &error);
    s->handle = 0;
  }
  return 0;
}

/* Protected adoption: an OOM caught by a business pcall still releases the
 * operation and all unclaimed accepted sockets, buffers and send snapshots. */
static int net_push_result(lua_State *L) {
  Task *task = lua_touserdata(L, 1);
  WsNetOp *op = task->net_op;
  const char *error = ws_net_op_error(op);
  enum WsNetOpKind kind = ws_net_op_kind(op);
  lua_settop(L, 0);
  if (error) {
    if (task->module->state == M_QUIESCING)
      error = "MODULE_STOPPING";
    net_failure(L, error);
    if (kind == WS_NET_WRITE) {
      lua_pushinteger(L, (lua_Integer)ws_net_op_bytes(op));
      return 3;
    }
    if (kind == WS_NET_RECVFROM) {
      lua_pushnil(L);
      lua_pushboolean(L, 0);
      return 4;
    }
    return 2;
  }
  if (kind == WS_NET_ACCEPT || kind == WS_NET_CONNECT) {
    NetSocket *socket =
        net_push_socket(L, task->module, ws_net_op_socket(op), 2);
    if (kind == WS_NET_ACCEPT) {
      lua_pushnil(L);
      net_push_address(L, ws_net_op_address(op));
    }
    /* User finalizers may stop a module during either Lua allocation. */
    if (ws_net_op_error(op) || !ws_net_op_socket(op)) {
      socket->handle = 0;
      lua_settop(L, 0);
      return net_failure(L, ws_net_op_error(op));
    }
    (void)ws_net_op_take_socket(op);
    return kind == WS_NET_ACCEPT ? 3 : 1;
  }
  if (kind == WS_NET_READ || kind == WS_NET_RECVFROM) {
    ws_bytebuf_push(L, ws_net_op_buffer(op));
    if (kind == WS_NET_RECVFROM) {
      lua_pushnil(L);
      net_push_address(L, ws_net_op_address(op));
      lua_pushboolean(L, ws_net_op_truncated(op));
    }
    if (ws_net_op_error(op)) {
      lua_settop(L, 0);
      net_failure(L, ws_net_op_error(op));
      if (kind == WS_NET_RECVFROM) {
        lua_pushnil(L);
        lua_pushboolean(L, 0);
        return 4;
      }
      return 2;
    }
    return kind == WS_NET_RECVFROM ? 4 : 1;
  }
  lua_pushinteger(L, (lua_Integer)ws_net_op_bytes(op));
  if (kind == WS_NET_WRITE) {
    lua_pushnil(L);
    lua_pushinteger(L, (lua_Integer)ws_net_op_bytes(op));
    return 3;
  }
  return 1;
}

static int net_continue(lua_State *L, int status, lua_KContext context) {
  (void)status;
  (void)context;
  Task *task = *(Task **)lua_getextraspace(L);
  if (!task || !task->net_op || !ws_net_op_done(task->net_op))
    return luaL_error(L, "NET_INVALID_WAIT");
  lua_settop(L, 0);
  lua_pushcfunction(L, net_push_result);
  lua_pushlightuserdata(L, task);
  int result = lua_pcall(L, 1, LUA_MULTRET, 0);
  ws_net_op_release(task->net_op);
  task->net_op = NULL;
  if (result != LUA_OK)
    return lua_error(L);
  return lua_gettop(L);
}

static int net_await(lua_State *L, Task *task, WsNetOp *op, WsNetError error) {
  if (!op)
    return net_failure(L, error.code);
  task->net_op = op;
  task->state = T_NET;
  /* Keep the arguments rooted. A temporary receiver must survive the wait. */
  return lua_yieldk(L, 0, 0, net_continue);
}

static int net_tcp_listen(lua_State *L) {
  Module *m = net_module(L, false);
  if (m->state==M_QUIESCING) return luaL_error(L,"MODULE_STOPPING: no new listeners during shutdown");
  WsNetAddress address = net_address(L, 1, 2);
  lua_Integer backlog = luaL_optinteger(L, 3, 128);
  luaL_argcheck(L, backlog >= 1 && backlog <= 65535, 3,
                "backlog must be 1..65535");
  WsNet *net = net_require(L, m);
  NetSocket *s = net_push_socket(L, m, 0, 1);
  net_live(L, m);
  WsNetError error = {0};
  if (ws_net_tcp_listen(net, m->incarnation, &address, (unsigned)backlog,
                        &s->handle, &error) < 0)
    return net_failure(L, error.code);
  return 1;
}

static int net_tcp_connect(lua_State *L) {
  Module *m = net_module(L, true);
  Task *task = api_task(L, m);
  WsNetAddress address = net_address(L, 1, 2);
  unsigned timeout = net_timeout(L, 3);
  WsNetError error = {0};
  WsNet *net = net_require(L, m);
  net_live(L, m);
  WsNetOp *op =
      ws_net_submit_connect(net, m->incarnation, &address,
                            runtime_clock_ms(m->rt), timeout, task, &error);
  return net_await(L, task, op, error);
}

static int net_udp_create(lua_State *L, bool connected) {
  Module *m = net_module(L, false);
  WsNetAddress address = net_address(L, 1, 2);
  WsNet *net = net_require(L, m);
  NetSocket *s = net_push_socket(L, m, 0, 3);
  net_live(L, m);
  WsNetError error = {0};
  WsNetAddress local = address;
  if (connected) {
    memset(local.bytes, 0, sizeof local.bytes);
    local.port = 0;
    local.scope_id = 0;
  }
  if (ws_net_udp_bind(net, m->incarnation, &local, &s->handle, &error) < 0)
    return net_failure(L, error.code);
  if (connected && ws_net_udp_connect(net, m->incarnation, s->handle, &address,
                                      &error) < 0) {
    (void)ws_net_close(net, m->incarnation, s->handle, NULL);
    s->handle = 0;
    return net_failure(L, error.code);
  }
  return 1;
}
static int net_udp_bind(lua_State *L) { return net_udp_create(L, false); }
static int net_udp_connect(lua_State *L) { return net_udp_create(L, true); }

static int net_accept(lua_State *L) {
  Module *m = net_module(L, true);
  if (m->state==M_QUIESCING) return luaL_error(L,"MODULE_STOPPING: no accept during shutdown");
  Task *task = api_task(L, m);
  NetSocket *s = net_socket(L, m, 1);
  unsigned timeout = net_timeout(L, 2);
  WsNetError error = {0};
  net_live(L, m);
  WsNetOp *op =
      ws_net_submit_accept(m->rt->net, m->incarnation, s->handle,
                           runtime_clock_ms(m->rt), timeout, task, &error);
  return net_await(L, task, op, error);
}

static int net_read_impl(lua_State *L, bool udp) {
  Module *m = net_module(L, true);
  Task *task = api_task(L, m);
  NetSocket *s = net_socket(L, m, udp ? 3 : 2);
  lua_Integer max = luaL_optinteger(L, 2, udp ? 65507 : 65536);
  luaL_argcheck(L, max > 0 && max <= (udp ? 65507 : 1048576), 2,
                "invalid max_bytes");
  unsigned timeout = net_timeout(L, 3);
  WsNetError error = {0};
  net_live(L, m);
  WsNetOp *op =
      udp ? ws_net_submit_recvfrom(
                m->rt->net, m->incarnation, s->handle, m->buffers, (size_t)max,
                runtime_clock_ms(m->rt), timeout, task, &error)
          : ws_net_submit_read(m->rt->net, m->incarnation, s->handle,
                               m->buffers, (size_t)max, runtime_clock_ms(m->rt),
                               timeout, task, &error);
  if (!op && udp) {
    net_failure(L, error.code);
    lua_pushnil(L);
    lua_pushboolean(L, 0);
    return 4;
  }
  return net_await(L, task, op, error);
}
static int net_read(lua_State *L) { return net_read_impl(L, false); }
static int net_recvfrom(lua_State *L) { return net_read_impl(L, true); }

static int net_send_impl(lua_State *L, int mode) {
  Module *m = net_module(L, true);
  Task *task = api_task(L, m);
  NetSocket *s = net_socket(L, m, mode == 0 ? 2 : 3);
  WsNetAddress address;
  WsNetAddress *destination = NULL;
  if (mode == 2) {
    address = net_address(L, 3, 4);
    destination = &address;
  }
  unsigned timeout = net_timeout(L, mode == 2 ? 5 : 3);
  WsNetError error = {0};
  net_live(L, m);
  WsByteBuf *buffer = ws_bytebuf_test(L, 2);
  luaL_argcheck(L, buffer != NULL, 2, "open ByteBuf required");
  WsNetOp *op =
      mode == 0
          ? ws_net_submit_write(m->rt->net, m->incarnation, s->handle, buffer,
                                runtime_clock_ms(m->rt), timeout, task, &error)
          : ws_net_submit_sendto(m->rt->net, m->incarnation, s->handle, buffer,
                                 destination, runtime_clock_ms(m->rt), timeout,
                                 task, &error);
  if (!op && mode == 0) {
    net_failure(L, error.code);
    lua_pushinteger(L, 0);
    return 3;
  }
  return net_await(L, task, op, error);
}
static int net_write(lua_State *L) { return net_send_impl(L, 0); }
static int net_send(lua_State *L) { return net_send_impl(L, 1); }
static int net_sendto(lua_State *L) { return net_send_impl(L, 2); }

static int net_shutdown_write(lua_State *L) {
  Module *m = net_module(L, false);
  NetSocket *s = net_socket(L, m, 2);
  WsNetError error = {0};
  if (ws_net_shutdown_write(m->rt->net, m->incarnation, s->handle, &error) < 0)
    return net_failure(L, error.code);
  lua_pushboolean(L, 1);
  return 1;
}
static int net_get_address(lua_State *L, bool peer) {
  Module *m = api_module(L);
  NetSocket *s = net_socket(L, m, 0);
  WsNetAddress address;
  WsNetError error = {0};
  int ok = peer ? ws_net_peer_address(m->rt->net, m->incarnation, s->handle,
                                      &address, &error)
                : ws_net_local_address(m->rt->net, m->incarnation, s->handle,
                                       &address, &error);
  if (ok < 0)
    return net_failure(L, error.code);
  net_push_address(L, &address);
  return 1;
}
static int net_local_address(lua_State *L) { return net_get_address(L, false); }
static int net_peer_address(lua_State *L) { return net_get_address(L, true); }

static int net_stats(lua_State *L) {
  Module *m = api_module(L);
  WsNetStats stats = {0};
  if (m->rt->net)
    ws_net_stats(m->rt->net, m->incarnation, &stats);
  lua_createtable(L, 0, 4);
  lua_pushinteger(L, (lua_Integer)stats.sockets);
  lua_setfield(L, -2, "sockets");
  lua_pushinteger(L, (lua_Integer)stats.pending);
  lua_setfield(L, -2, "pending");
  lua_pushinteger(L, (lua_Integer)stats.write_bytes);
  lua_setfield(L, -2, "write_bytes");
#ifdef __APPLE__
  lua_pushliteral(L, "kqueue");
#else
  lua_pushliteral(L, "epoll");
#endif
  lua_setfield(L, -2, "backend");
  return 1;
}

static int push_net_api(lua_State *L, Module *m) {
  static const luaL_Reg net_methods[] = {
      {"tcp_listen", net_tcp_listen}, {"tcp_connect", net_tcp_connect},
      {"udp_bind", net_udp_bind},     {"udp_connect", net_udp_connect},
      {"stats", net_stats},           {NULL, NULL}};
  static const luaL_Reg socket_methods[] = {
      {"accept", net_accept},
      {"read", net_read},
      {"write", net_write},
      {"recvfrom", net_recvfrom},
      {"send", net_send},
      {"sendto", net_sendto},
      {"shutdown_write", net_shutdown_write},
      {"close", net_close},
      {"local_address", net_local_address},
      {"peer_address", net_peer_address},
      {NULL, NULL}};
  if (luaL_newmetatable(L, NET_SOCKET_MT)) {
    lua_pushcfunction(L, net_finalize);
    lua_setfield(L, -2, "__gc");
    lua_pushcfunction(L, net_finalize);
    lua_setfield(L, -2, "__close");
    lua_pushliteral(L, "ws.net.socket");
    lua_setfield(L, -2, "__metatable");
    lua_newtable(L);
    lua_pushlightuserdata(L, m);
    luaL_setfuncs(L, socket_methods, 1);
    lua_setfield(L, -2, "__index");
  }
  lua_pop(L, 1);
  lua_newtable(L);
  lua_pushlightuserdata(L, m);
  luaL_setfuncs(L, net_methods, 1);
  return 1;
}

static bool runtime_net_poll(Runtime *rt, int wait_ms) {
  if (!rt->net)
    return false;
  WsNetError error = {0};
  if (ws_net_poll(rt->net, runtime_clock_ms(rt), wait_ms, &error) < 0)
    report(rt, "network", error.code ? error.code : "NET_POLL");
  bool progressed = false;
  WsNetOp *op;
  while ((op = ws_net_take_completion(rt->net))) {
    if (ws_wcp_complete(rt->wcp, op, runtime_clock_ms(rt))) { progressed = true; continue; }
    Task *task = ws_net_op_context(op);
    if (task && task->net_op == op && task->state == T_NET &&
        task->module->incarnation == ws_net_op_owner(op)) {
      task->state = T_READY;
      progressed = true;
    } else
      ws_net_op_release(op);
  }
  return progressed;
}

static size_t net_config_size(lua_State *L, int table, const char *key,
                              size_t fallback) {
  lua_getfield(L, table, key);
  if (lua_isnil(L, -1)) {
    lua_pop(L, 1);
    return fallback;
  }
  lua_Integer n = luaL_checkinteger(L, -1);
  if (n < 0 || (uint64_t)n > SIZE_MAX)
    luaL_error(L, "INVALID_CONFIG: %s", key);
  lua_pop(L, 1);
  return (size_t)n;
}

static void configure_network(lua_State *L, Runtime *rt, int config) {
  ws_buf_limits_default(&rt->buffer_limits);
  ws_net_limits_default(&rt->net_limits);
  lua_getfield(L, config, "bytebuf");
  if (!lua_isnil(L, -1)) {
    luaL_checktype(L, -1, LUA_TTABLE);
    int t = lua_gettop(L);
#define BUF_CONFIG(k)                                                          \
  rt->buffer_limits.k = net_config_size(L, t, #k, rt->buffer_limits.k)
    BUF_CONFIG(process_bytes);
    BUF_CONFIG(owner_bytes);
    BUF_CONFIG(cache_bytes);
    BUF_CONFIG(max_buffer_bytes);
    BUF_CONFIG(max_segments);
    BUF_CONFIG(max_views);
#undef BUF_CONFIG
  }
  lua_pop(L, 1);
  lua_getfield(L, config, "network");
  if (!lua_isnil(L, -1)) {
    luaL_checktype(L, -1, LUA_TTABLE);
    int t = lua_gettop(L);
#define NET_CONFIG(k)                                                          \
  rt->net_limits.k = net_config_size(L, t, #k, rt->net_limits.k)
    NET_CONFIG(max_sockets);
    NET_CONFIG(max_sockets_per_owner);
    NET_CONFIG(max_pending);
    NET_CONFIG(max_write_bytes);
    NET_CONFIG(max_write_bytes_per_owner);
    NET_CONFIG(max_write_bytes_per_socket);
    size_t timeout = net_config_size(L, t, "default_timeout_ms",
                                     rt->net_limits.default_timeout_ms);
    size_t ops = net_config_size(L, t, "max_ops_per_poll",
                                 rt->net_limits.max_ops_per_poll);
    if (timeout > INT_MAX || ops > UINT_MAX)
      luaL_error(L, "INVALID_CONFIG: network limits");
    rt->net_limits.default_timeout_ms = (unsigned)timeout;
    rt->net_limits.max_ops_per_poll = (unsigned)ops;
    NET_CONFIG(max_bytes_per_poll);
#undef NET_CONFIG
  }
  lua_pop(L, 1);
  char error[256];
  if (!ws_net_limits_validate(&rt->net_limits, error, sizeof error))
    luaL_error(L, "%s", error);
  rt->buffers =
      ws_buf_pool_create(&rt->buffer_limits, rt->options.allocator,
                         rt->options.allocator_context, error, sizeof error);
  if (!rt->buffers)
    luaL_error(L, "%s", error);
}
