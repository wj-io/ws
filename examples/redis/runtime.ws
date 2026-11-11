-- source_root 指向业务源码根；运行时自动使用 modules/.ws-build/current 构建代。
-- 先运行 python3 tools/build_examples.py --only <name> 或 ws build --project modules。
return {
   conf_files={"database.ini"},
   source_root="modules",
   modules={
      app={entry_script="app/main.ws",startup_args={port=8082},max_payload_bytes=8388608},
   },
   start={{name="app"}},
}
